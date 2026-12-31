// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// usbkbd.c: USB keyboard
//
// On every change the keyboard sends a report of 8 bytes: the modifier keys, an
// empty byte and the numbers of up to 6 pressed keys. The number only tells the
// place of the key, not the character

#include "bios.h"
#include "usbkbd.h"
#include "mmu.h"
#include "timer.h"
#include "usb.h"

// Layout: 0 = British, 1 = American
#define LAYOUT_US 1

#define KEYBOARDS   2
#define REPORTS     16          // the controller collects this many reports
#define REPORT_SIZE 64

#define CTRL  0x11              // modifier keys, left and right
#define SHIFT 0x22
#define ALT   0x44

#define KEY_CAPS_LOCK 57

#define FIRST_REPEAT 500000     // holding a key: microseconds until the
#define NEXT_REPEAT  33000      // first and until the further repeats

static struct keyboard {
    struct usb_device *device;
    uint32_t interface, max_packet;
    uint8_t  pressed[6];        // from the last report
    int      failures;
} keyboards[KEYBOARDS];
static int count = 0;

static FOR_DEVICES(4096)
    uint8_t reports[KEYBOARDS][REPORTS][REPORT_SIZE];
static FOR_DEVICES(64) uint8_t leds;

static char     queue[64];      // finished characters
static unsigned queue_first = 0, queue_count = 0;

static int      caps_lock = 0, leds_changed = 0;
static uint8_t  held = 0, held_modifiers;       // key that is repeating
static uint64_t next_repeat;

// ---- From key to character ----

// Keys 30 to 56: without and with Shift. Keys 40 to 44 are Enter, Esc,
// Backspace, Tab and Space
#if LAYOUT_US
static const char plain[]   = "1234567890\r\x1b\x7f\t -=[]\\\\;'`,./";
static const char shifted[] = "!@#$%^&*()\r\x1b\x7f\t _+{}||:\"~<>?";
#else
static const char plain[]   = "1234567890\r\x1b\x7f\t -=[]##;'`,./";
static const char shifted[] = "!\"\x9c$%^&*()\r\x1b\x7f\t _+{}~~:@\xaa<>?";
#endif                          // 9C is the pound sign, AA the not sign

// Numeric keypad, keys 84 to 99
static const char keypad[] = "/*-+\r1234567890.";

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

static void put_key(uint8_t key, int modifiers)
{
    int shift = (modifiers & SHIFT) != 0;
    char c;

    if (key >= 58 && key <= 69) {
        put_special(function_keys[key - 58], '~', modifiers);
        return;
    }
    if (key >= 73 && key <= 78) {
        put_special(edit_keys[key - 73], '~', modifiers);
        return;
    }
    if (key >= 79 && key <= 82) {               // right, left, down, up
        put_special(0, "CDBA"[key - 79], modifiers);
        return;
    }

    if (key >= 4 && key <= 29)
        c = (shift != caps_lock ? 'A' : 'a') + key - 4;
    else if (key >= 30 && key <= 56)
        c = shift ? shifted[key - 30] : plain[key - 30];
    else if (key >= 84 && key <= 99)
        c = keypad[key - 84];
    else if (key == 100)                        // to the left of the Z
        c = shift ? '|' : '\\';
    else
        return;

    if (c == '\t' && shift) {
        put("\x1b[Z", 3);
        return;
    }
    if (modifiers & CTRL) {
        if (key >= 4 && key <= 29)                    c = key - 3;
        else if (c == '\r')                           c = '\n';
        else if (c == '[' || c == '\\' || c == ']')   c &= 0x1F;
        else if (c >= ' ' && c != 0x7F)               return;
    }
    if (modifiers & ALT) {
        char s[2] = { 0x1B, c };
        put(s, 2);
    } else {
        put(&c, 1);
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
        put_key(key, data[0]);
        held = key;
        next_repeat = micros() + FIRST_REPEAT;
    }
    if (held && contains(k->pressed, held) && !contains(data + 2, held))
        held = 0;
    held_modifiers = data[0];
    for (int i = 0; i < 6; i++) k->pressed[i] = data[2 + i];
}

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

static int other_used = 0;

void keyboard_report(const uint8_t *data)
{
    static struct keyboard other;
    other_used = 1;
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
        put_key(held, held_modifiers);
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
                                      .max_packet = max_packet };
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
