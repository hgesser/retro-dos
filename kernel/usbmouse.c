// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// usbmouse.c: USB mouse
//
// A mouse sends a report when something changes. It describes itself what is where in
// there, because every model does this differently ("Device Class Definition for HID",
// chapter 6.2.2). If we do not understand that, we ask for the simple reports from the
// appendix of this standard: buttons, x and y in one byte each, but no wheel

#include "bdos.h"
#include "bios.h"
#include "mmu.h"
#include "usb.h"
#include "usbmouse.h"

#define MICE        2
#define REPORTS     16          // the controller collects this many reports
#define REPORT_SIZE 64

#define GET_DESCRIPTOR 6
#define DESCRIPTION    0x22
#define SET_IDLE       0x0A
#define SET_PROTOCOL   0x0B

static struct mouse {
    struct usb_device *device;
    uint32_t max_packet;
    struct mouse_layout layout;
    int      failures;
} mice[MICE];
static int listening = 0;           // so many of them
static int present = 0;             // together with those from mouse_present()

static FOR_DEVICES(4096) uint8_t reports[MICE][REPORTS][REPORT_SIZE];

// ---- Description of the reports ----

#define PAGE_DESKTOP 1
#define PAGE_BUTTONS 9
#define USAGE_X      0x30
#define USAGE_Y      0x31
#define USAGE_WHEEL  0x38
#define IDS          16             // so many kinds of reports
#define USAGES       16
#define SAVED        4

#define CONSTANT     1              // only fills up
#define RELATIVE     4

int mouse_parse(const uint8_t *p, uint32_t length, struct mouse_layout *layout)
{
    struct { uint32_t page, size, count, id; } now = { 0 }, saved[SAVED];
    struct { uint32_t id, bits; } used[IDS] = { 0 };    // the length up to here
    uint32_t kinds = 0, depth = 0;
    uint32_t usages[USAGES], usage_count = 0, usage_min = 0, usage_max = 0;
    struct mouse_layout found = { 0 };
    struct mouse_layout fields[IDS] = { 0 };

    for (uint32_t i = 0; i < length; ) {
        uint8_t head = p[i++];
        if (head == 0xFE) {                     // long item, there are none so far
            if (i >= length) return 0;
            i += 2 + p[i];
            continue;
        }
        uint32_t size = head & 3, value = 0;
        if (size == 3) size = 4;
        if (size > length - i) return 0;
        for (uint32_t b = 0; b < size; b++) value |= (uint32_t)p[i + b] << 8 * b;
        i += size;

        switch (head & 0xFC) {
        case 0x04: now.page  = value;  break;
        case 0x74: now.size  = value;  break;
        case 0x94: now.count = value;  break;
        case 0x84: now.id    = value;  found.has_id = 1;  break;
        case 0xA4:
            if (depth == SAVED) return 0;
            saved[depth].page  = now.page;   saved[depth].size = now.size;
            saved[depth].count = now.count;  saved[depth++].id = now.id;
            break;
        case 0xB4:
            if (depth == 0) return 0;
            now.page  = saved[--depth].page;   now.size = saved[depth].size;
            now.count = saved[depth].count;    now.id   = saved[depth].id;
            break;
        // With 4 bytes the page is in the upper half
        case 0x08:
            if (usage_count < USAGES)
                usages[usage_count++] = size == 4 ? value : now.page << 16 | value;
            break;
        case 0x18: usage_min = size == 4 ? value : now.page << 16 | value;  break;
        case 0x28: usage_max = size == 4 ? value : now.page << 16 | value;  break;
        case 0x80: {                            // input: such fields come next
            uint32_t k = 0;
            while (k < kinds && used[k].id != now.id) k++;
            if (k == IDS || now.size > 32 || now.count > 8 * REPORT_SIZE) return 0;
            if (k == kinds) used[kinds++].id = now.id;
            struct mouse_layout *f = &fields[k];
            for (uint32_t n = 0; n < now.count; n++, used[k].bits += now.size) {
                if (value & CONSTANT) continue;
                uint32_t usage = usage_count
                    ? usages[n < usage_count ? n : usage_count - 1]
                    : usage_min + n <= usage_max ? usage_min + n : 0;
                struct mouse_field field = { used[k].bits, now.size };
                if (usage >> 16 == PAGE_BUTTONS && now.size == 1) {
                    uint32_t number = usage & 0xFFFF;
                    if (number >= 1 && number <= 3) f->buttons[number - 1] = field;
                }
                if (usage >> 16 != PAGE_DESKTOP || !(value & RELATIVE)) continue;
                if ((usage & 0xFFFF) == USAGE_X     && !f->x.bits)     f->x     = field;
                if ((usage & 0xFFFF) == USAGE_Y     && !f->y.bits)     f->y     = field;
                if ((usage & 0xFFFF) == USAGE_WHEEL && !f->wheel.bits) f->wheel = field;
            }
            break;
        }
        }
        // After input, output, feature, collection and its end, the usages start again
        if ((head & 0x0C) == 0) usage_count = usage_min = usage_max = 0;
    }

    for (uint32_t k = 0; k < kinds; k++)
        if (fields[k].x.bits && fields[k].y.bits) {
            fields[k].has_id = found.has_id;
            fields[k].id     = used[k].id;
            *layout = fields[k];
            return 1;
        }
    return 0;
}

// Fetch a number from a report, 0 if the report is too short
static int32_t get(struct mouse_field f, const uint8_t *data, uint32_t n)
{
    if (f.bits == 0 || f.at + f.bits > n * 8) return 0;
    uint32_t v = 0;
    for (uint32_t i = 0; i < f.bits; i++)
        v |= (uint32_t)(data[(f.at + i) / 8] >> (f.at + i) % 8 & 1) << i;
    if (f.bits > 1 && f.bits < 32 && v >> (f.bits - 1)) v |= ~0u << f.bits;
    return v;
}

int mouse_decode(const struct mouse_layout *l, const uint8_t *data, uint32_t n,
                 struct mouse_event *event)
{
    if (l->has_id) {
        if (n == 0 || data[0] != l->id) return 0;
        data++;
        n--;
    }
    if (l->x.at + l->x.bits > n * 8 || l->y.at + l->y.bits > n * 8) return 0;
    *event = (struct mouse_event){ get(l->x, data, n), get(l->y, data, n),
                                   get(l->wheel, data, n), 0 };
    for (int i = 0; i < 3; i++)
        event->buttons |= (uint32_t)get(l->buttons[i], data, n) << i;
    return 1;
}

// ---- Events ----

#define EVENTS 32
static struct mouse_event events[EVENTS];
static unsigned first = 0, count = 0;
static uint32_t buttons = 0;            // after the last event

void mouse_moved(int x, int y, int wheel, uint32_t new_buttons)
{
    // Without room movements still count, and the buttons are right in the end
    struct mouse_event *last = &events[(first + count - 1) % EVENTS];
    if (count == EVENTS || (count > 0 && new_buttons == buttons)) {
        last->x      += x;
        last->y      += y;
        last->wheel  += wheel;
        last->buttons = new_buttons;
    } else if (x || y || wheel || new_buttons != buttons) {
        events[(first + count++) % EVENTS] =
            (struct mouse_event){ x, y, wheel, new_buttons };
    }
    buttons = new_buttons;
}

void mouse_present(int on)
{
    present += on ? 1 : -1;
    if (!on && buttons) mouse_moved(0, 0, 0, 0);    // no button gets stuck
}

// Called by the USB driver as soon as a report is there
static void report(struct endpoint *e, const uint8_t *data, uint32_t n)
{
    struct mouse_event event;
    for (int i = 0; i < MICE; i++) {
        if (!mice[i].device || &mice[i].device->mouse != e) continue;
        mice[i].failures = 0;
        if (mouse_decode(&mice[i].layout, data, n, &event))
            mouse_moved(event.x, event.y, event.wheel, event.buttons);
    }
}

int mouse_read(struct mouse_event *event)
{
    if (listening) xhci_poll();
    for (int i = 0; i < MICE; i++) {
        struct mouse *m = &mice[i];
        if (!m->device || !m->device->mouse.failed || m->failures >= 3) continue;
        m->failures++;                  // after 3 errors it is probably gone
        usb_clear_halt(m->device, &m->device->mouse);
        xhci_listen(m->device, &m->device->mouse, reports[i], REPORTS, REPORT_SIZE,
                    m->max_packet);
    }
    if (!event) count = 0;
    if (count == 0) return present ? 0 : ERR_NOT_FOUND;
    *event = events[first];
    first = (first + 1) % EVENTS;
    count--;
    return 1;
}

// ---- Devices ----

void mouse_add(struct usb_device *d, uint32_t interface, uint32_t max_packet,
               uint8_t *buf, uint32_t length)
{
    if (listening == MICE || max_packet > REPORT_SIZE) return;
    static const struct mouse_layout simple = {
        .buttons = { { 0, 1 }, { 1, 1 }, { 2, 1 } }, .x = { 8, 8 }, .y = { 16, 8 }
    };
    struct mouse_layout layout;
    int n = length ? xhci_control(d, 0x81, GET_DESCRIPTOR, DESCRIPTION << 8, interface,
                                  buf, length) : 0;
    int known = n > 0 && mouse_parse(buf, n, &layout);
    if (!known) layout = simple;
    // 1 = as in the description, this should be so already, then an error is no harm
    if (xhci_control(d, 0x21, SET_PROTOCOL, known, interface, 0, 0) != 0 && !known)
        return;
    xhci_control(d, 0x21, SET_IDLE, 0, interface, 0, 0);    // only on changes

    int i = 0;
    while (mice[i].device) i++;         // one is free, see above
    mice[i] = (struct mouse){ .device = d, .max_packet = max_packet,
                              .layout = layout };
    d->mouse.report = report;
    xhci_listen(d, &d->mouse, reports[i], REPORTS, REPORT_SIZE, max_packet);
    listening++;
    mouse_present(1);
}

void mouse_remove(struct usb_device *d)
{
    for (int i = 0; i < MICE; i++)
        if (mice[i].device == d) {
            mice[i].device = 0;
            listening--;
            mouse_present(0);
        }
}
