// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// usbkbd.c: USB keyboard
//
// On every change the keyboard sends a report of 8 bytes: the modifier keys, an
// empty byte and the numbers of up to 6 pressed keys. The number only tells the
// place of the key, not the character. That depends on the layout, see keymap.c, and
// every keyboard has its own

#include "bdos.h"
#include "bios.h"
#include "keymap.h"
#include "usbkbd.h"
#include "mmu.h"
#include "timer.h"
#include "usb.h"

#define KEYBOARDS   4           // receivers of wireless mice often count as one, too
#define REPORTS     16          // the controller collects this many reports
#define REPORT_SIZE 64

#define CTRL  0x11              // modifier keys, left and right
#define SHIFT 0x22
#define ALT   0x44
#define ALTGR 0x40              // the right Alt key

#define KEY_CAPS_LOCK 57
#define KEY_F1        58

#define FIRST_REPEAT 500000     // holding a key: microseconds until the
#define NEXT_REPEAT  33000      // first and until the further repeats

static struct keyboard {
    struct usb_device *device;
    uint32_t interface, max_packet;
    uint8_t  pressed[6];        // from the last report
    int      failures;
    const struct layout *layout;
    int      american;          // for the moment, after Ctrl-Alt-F1
    char     accent;            // waits for the next character, 0 = none
} keyboards[KEYBOARDS];
static int count = 0;

// The keyboard of QEMU, which is not at an xHCI controller
#define OTHER_ID 0x06270001
static struct keyboard other;
static int other_used = 0;

static FOR_DEVICES(4096)
    uint8_t reports[KEYBOARDS][REPORTS][REPORT_SIZE];
static FOR_DEVICES(64) uint8_t leds;

static char     queue[64];      // finished characters
static unsigned queue_first = 0, queue_count = 0;

static int      caps_lock = 0, leds_changed = 0;
static uint8_t  held = 0, held_modifiers;       // key that is repeating
static struct keyboard *held_on;                // and its keyboard
static uint64_t next_repeat;

// ---- From key to character ----

// ESC [ number ~, keys 58 to 69: F1 to F12
static const uint8_t function_keys[] = { 11, 12, 13, 14, 15, 17,
                                         18, 19, 20, 21, 23, 24 };
// Keys 73 to 78: Ins, Home, Page Up, Del, End, Page Down
static const uint8_t edit_keys[] = { 2, 1, 5, 3, 4, 6 };

// Queue characters, a sequence completely or not at all
static void put(const char *s, unsigned n)
{
    if (queue_count + n > sizeof queue) return;
    while (n-- > 0)
        queue[(queue_first + queue_count++) % sizeof queue] = *s++;
}

// ESC sequence: number 0 = arrow key, then end names the key
static void put_special(int number, char end, int modifiers)
{
    char s[8];
    unsigned n = 0;
    int m = 1 + (modifiers & SHIFT ? 1 : 0) + (modifiers & ALT ? 2 : 0)
              + (modifiers & CTRL ? 4 : 0);
    s[n++] = 0x1B;
    s[n++] = '[';
    if (number == 0 && m > 1) number = 1;
    if (number >= 10) s[n++] = '0' + number / 10;
    if (number > 0)   s[n++] = '0' + number % 10;
    if (m > 1) {
        s[n++] = ';';
        s[n++] = '0' + m;
    }
    s[n++] = end;
    put(s, n);
}

// Accents wait for the next character
static void put_char(struct keyboard *k, char c)
{
    char s[2];
    unsigned n = 0;
    char accent = k->accent;
    k->accent = 0;

    if (accent) {
        if (c == 0x7F) return;                  // Backspace takes back the accent
        char both = accent_with(accent, c);
        if (both)           c = both;
        else if (c == ' ' || c == accent)       // twice, or with Space: the accent itself
            c = accent_alone(accent);
        else if (c != 0x1B) s[n++] = accent_alone(accent);
    }
    if (c <= ACCENT_LAST && c > 0) k->accent = c;
    else                           s[n++] = c;
    put(s, n);
}

static void put_key(struct keyboard *k, uint8_t key, int modifiers)
{
    const struct layout *layout = k->american ? layout_us : k->layout;
    int shift = (modifiers & SHIFT) != 0;

    // As in MS-DOS: Ctrl-Alt-F1 = American, Ctrl-Alt-F2 = back to the layout
    if ((key == KEY_F1 || key == KEY_F1 + 1) && modifiers & CTRL && modifiers & ALT) {
        k->american = key == KEY_F1;
        k->accent = 0;
        return;
    }
    if (key >= KEY_F1 && key <= 69) {
        k->accent = 0;
        put_special(function_keys[key - KEY_F1], '~', modifiers);
        return;
    }
    if (key >= 73 && key <= 78) {
        k->accent = 0;
        put_special(edit_keys[key - 73], '~', modifiers);
        return;
    }
    if (key >= 79 && key <= 82) {               // right, left, down, up
        k->accent = 0;
        put_special(0, "CDBA"[key - 79], modifiers);
        return;
    }

    // If there is a third character on the key, AltGr or Ctrl-Alt selects it. For all
    // other keys AltGr is a second Alt
    char c = 0;
    if (modifiers & ALTGR || (modifiers & CTRL && modifiers & ALT)) {
        c = layout_altgr(layout, key);
        if (c) modifiers &= modifiers & ALTGR ? ~ALT : ~(ALT | CTRL);
    }
    if (!c) c = layout_char(layout, key, shift, caps_lock);
    if (!c) return;

    if (c == '\t' && shift) {
        put("\x1b[Z", 3);
        return;
    }
    if (modifiers & CTRL) {
        char letter = c & ~('a' - 'A');
        if (letter >= 'A' && letter <= 'Z')           c = letter - 'A' + 1;
        else if (c == '\r')                           c = '\n';
        else if (c == '[' || c == '\\' || c == ']')   c &= 0x1F;
        else if (c <= ACCENT_LAST || (c >= ' ' && c != 0x7F)) return;
        k->accent = 0;                          // Ctrl-A to Ctrl-D look like accents
        if (!(modifiers & ALT)) put(&c, 1);
    } else if (!(modifiers & ALT)) {
        put_char(k, c);
    }
    if (modifiers & ALT) {
        char s[2] = { 0x1B, c };
        k->accent = 0;
        put(s, 2);
    }
}

// ---- Reports ----

static int contains(const uint8_t *keys, uint8_t key)
{
    for (int i = 0; i < 6; i++)
        if (keys[i] == key) return 1;
    return 0;
}

static void handle(struct keyboard *k, const uint8_t *data)
{
    if (data[2] == 1) return;           // too many keys at once

    for (int i = 2; i < 8; i++) {
        uint8_t key = data[i];
        if (key < 4 || contains(k->pressed, key)) continue;
        if (key == KEY_CAPS_LOCK) {
            caps_lock = !caps_lock;
            leds_changed = 1;
            continue;
        }
        put_key(k, key, data[0]);
        held = k->accent ? 0 : key;             // accents do not repeat
        held_on = k;
        next_repeat = micros() + FIRST_REPEAT;
    }
    if (k == held_on) {
        if (!contains(data + 2, held)) held = 0;
        held_modifiers = data[0];
    }
    for (int i = 0; i < 6; i++) k->pressed[i] = data[2 + i];
}

// ---- Layouts ----

// Rules survive when a keyboard is removed. They are for a model, or for one keyboard:
// then also remember where it was connected, as there may be two of the same model
static const struct layout *usual = 0;          // for all keyboards without a rule
#define RULES 16
static struct rule {
    uint32_t id;                                // vendor and product, 0 = free
    uint32_t place;                             // 0 = the whole model
    const struct layout *layout;
} rules[RULES];

static uint32_t id_of(const struct keyboard *k)
{
    return k == &other ? OTHER_ID : k->device->id;
}

static uint32_t place_of(const struct usb_device *d)
{
    return d->root_port << 20 | d->route;
}

static struct rule *find_rule(uint32_t id, uint32_t place)
{
    for (int i = 0; i < RULES; i++)
        if (rules[i].id == id && rules[i].place == place) return &rules[i];
    return 0;
}

// Layout for a keyboard that was just connected
static const struct layout *layout_for(uint32_t id, uint32_t place)
{
    const struct rule *r = find_rule(id, place);
    if (!r) r = find_rule(id, 0);
    // It may have moved to a different port. But if there is another one of this model,
    // the rule could be meant for that one
    int same = 0;
    for (int i = 0; i < KEYBOARDS; i++)
        same |= keyboards[i].device && keyboards[i].device->id == id;
    for (int i = 0; !r && !same && i < RULES; i++)
        if (rules[i].id == id) r = &rules[i];
    if (r && r->id) return r->layout;
    return usual ? usual : layout_us;
}

// Number n, from 0. 0 = there is none
static struct keyboard *keyboard_number(uint32_t n)
{
    for (int i = 0; i < KEYBOARDS; i++)
        if (keyboards[i].device && n-- == 0) return &keyboards[i];
    return other_used && n == 0 ? &other : 0;
}

static void use(struct keyboard *k, const struct layout *l)
{
    k->layout   = l;
    k->american = 0;
    k->accent   = 0;
}

int keyboard_info(uint32_t n, struct keyboard_info *info)
{
    const struct keyboard *k = n == KEYBOARD_NEW ? 0 : keyboard_number(n);
    if (!k && n != KEYBOARD_NEW) return ERR_NOT_FOUND;
    *info = (struct keyboard_info){ .american = k && k->american };
    const char *name = layout_name(k ? k->layout : usual ? usual : layout_us);
    for (int i = 0; name[i]; i++) info->layout[i] = name[i];
    if (!k) return 0;
    info->vendor_id  = id_of(k) >> 16;
    info->product_id = id_of(k) & 0xFFFF;
    if (k == &other) {
        __builtin_memcpy(info->vendor, "QEMU", 5);
        return 0;
    }
    __builtin_memcpy(info->vendor,  k->device->vendor,  DEVICE_NAME);
    __builtin_memcpy(info->product, k->device->product, DEVICE_NAME);
    return 0;
}

int keyboard_layout(const char *name, uint32_t which)
{
    const struct layout *l = layout_find(name);
    if (!l) return ERR_NAME;

    struct keyboard *one = 0;
    uint32_t id = which, place = 0;
    if (which > 0 && which <= 0xFFFF) {
        one = keyboard_number(which - 1);
        if (!one) return ERR_NOT_FOUND;
        id = id_of(one);
        if (one != &other) place = place_of(one->device);
    } else {
        // For all, or for a model: forget the rules for single ones
        for (int i = 0; i < RULES; i++)
            if (which == 0 || rules[i].id == which) rules[i].id = 0;
    }
    if (which == 0) {
        usual = l;
    } else {
        struct rule *r = find_rule(id, place);
        for (int i = 0; !r && i < RULES; i++)
            if (!rules[i].id) r = &rules[i];
        if (!r) return ERR_FULL;
        *r = (struct rule){ id, place, l };
    }
    struct keyboard *k;
    for (uint32_t n = 0; (k = keyboard_number(n)); n++)
        if (one ? k == one : which == 0 || id_of(k) == which) use(k, l);
    return 0;
}

void keyboard_present(void)
{
    if (other_used) return;
    other_used = 1;
    use(&other, layout_for(OTHER_ID, 0));
}

// ---- USB ----

// Called by the USB driver as soon as a report is there
static void report(struct endpoint *e, const uint8_t *data, uint32_t n)
{
    struct keyboard *k = keyboards;
    while (k < keyboards + KEYBOARDS && (!k->device || &k->device->in != e))
        k++;
    if (k == keyboards + KEYBOARDS || n < 8) return;
    k->failures = 0;
    handle(k, data);
}

void keyboard_report(const uint8_t *data)
{
    keyboard_present();
    handle(&other, data);
}

static void poll(void)
{
    if (count == 0 && !other_used) return;
    xhci_poll();

    for (int i = 0; i < KEYBOARDS; i++) {
        struct keyboard *k = &keyboards[i];
        if (!k->device || !k->device->in.failed || k->failures >= 3) continue;
        k->failures++;                  // after 3 errors it is probably gone
        held = 0;
        usb_clear_halt(k->device, &k->device->in);
        xhci_listen(k->device, &k->device->in, reports[i], REPORTS,
                    REPORT_SIZE, k->max_packet);
    }

    if (leds_changed) {
        leds_changed = 0;
        leds = caps_lock ? 1 << 1 : 0;
        for (int i = 0; i < KEYBOARDS; i++)
            if (keyboards[i].device && keyboards[i].failures < 3)
                xhci_control(keyboards[i].device, 0x21, 0x09, 0x0200,
                             keyboards[i].interface, &leds, 1);
    }

    // Only repeat if the program keeps up with reading
    if (held && queue_count == 0 && micros() > next_repeat) {
        put_key(held_on, held, held_modifiers);
        next_repeat = micros() + NEXT_REPEAT;
    }
}

void keyboard_add(struct usb_device *d, uint32_t interface,
                  uint32_t max_packet)
{
    if (count == KEYBOARDS || max_packet > REPORT_SIZE) return;
    // simple reports as described above, and only on changes
    if (xhci_control(d, 0x21, 0x0B, 0, interface, 0, 0) != 0) return;
    xhci_control(d, 0x21, 0x0A, 0, interface, 0, 0);

    int i = 0;
    while (keyboards[i].device) i++;    // one is free, see above
    keyboards[i] = (struct keyboard){ .device = d, .interface = interface,
                                      .max_packet = max_packet,
                                      .layout = layout_for(d->id, place_of(d)) };
    d->in.report = report;
    xhci_listen(d, &d->in, reports[i], REPORTS, REPORT_SIZE, max_packet);
    count++;
    leds_changed = 1;                   // light to match caps_lock
}

void keyboard_remove(struct usb_device *d)
{
    for (int i = 0; i < KEYBOARDS; i++)
        if (keyboards[i].device == d) {
            keyboards[i].device = 0;
            count--;
            held = 0;                   // no key gets stuck
        }
}

int keyboard_ready(void)
{
    poll();
    return queue_count > 0;
}

char keyboard_read(void)
{
    char c = queue[queue_first];
    queue_first = (queue_first + 1) % sizeof queue;
    queue_count--;
    return c;
}
