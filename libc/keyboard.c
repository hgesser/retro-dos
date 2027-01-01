// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// keyboard.c: turns the ESC sequences of a terminal back into keys

#include <string.h>
#include <time.h>
#include "internal.h"
#include "keyboard.h"

static int      waiting = 0;        // key and shift are valid
static unsigned key;
static int      shift;
static int      later = -1;         // character that comes after the key

static int input_ready(void)
{
    return later >= 0 || bdos_call(0x0B, 0) != 0;
}

// Next character of a sequence. A sequence arrives in one piece, so after a
// short pause it was a single key: -1
static int next_char(void)
{
    clock_t start = clock();
    while (!input_ready())
        if (clock() - start > 5) return -1;
    return bdos_call(0x08, 0);
}

static void set(int scan, int ascii, int modifiers)
{
    key = scan << 8 | ascii;
    shift = modifiers;
    waiting = 1;
}

static int letter_scan(int c)
{
    static const char rows[] = "qwertyuiop\0\0\0\0asdfghjkl\0\0\0\0\0zxcvbnm";
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (c < 'a' || c > 'z') return 0;
    return 0x10 + ((const char *)memchr(rows, c, sizeof rows) - rows);
}

// Special key with modifier keys, plain = scan code without them
static void special(int plain, int modifiers)
{
    static const uint8_t with_ctrl[][2] = {
        { 0x47, 0x77 }, { 0x48, 0x8D }, { 0x49, 0x84 }, { 0x4B, 0x73 },
        { 0x4D, 0x74 }, { 0x4F, 0x75 }, { 0x50, 0x91 }, { 0x51, 0x76 },
        { 0x52, 0x92 }, { 0x53, 0x93 },
    };
    int scan = plain;
    if (plain >= 0x3B && plain <= 0x44) {               // F1 to F10
        if      (modifiers & KEY_ALT)   scan += 0x68 - 0x3B;
        else if (modifiers & KEY_CTRL)  scan += 0x5E - 0x3B;
        else if (modifiers & KEY_SHIFT) scan += 0x54 - 0x3B;
    } else if (modifiers & KEY_CTRL) {
        for (unsigned i = 0; i < sizeof with_ctrl / 2; i++)
            if (with_ctrl[i][0] == plain) scan = with_ctrl[i][1];
    }
    set(scan, 0, modifiers);
}

// ESC [ numbers letter, the second number tells the modifier keys
static void control_sequence(void)
{
    static const uint8_t numbered[] = {     // ESC [ number ~
        0, 0x47, 0x52, 0x53, 0x4F, 0x49, 0x51, 0x47, 0x4F, 0, 0,
        0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0, 0x40, 0x41, 0x42, 0x43, 0x44,
    };
    int n[2] = { 0, 0 }, count = 0, c;
    while ((c = next_char()) >= 0 && c < '@') {
        if (c == ';') count++;
        else if (c >= '0' && c <= '9' && count < 2 && n[count] < 1000)
            n[count] = n[count] * 10 + c - '0';
    }
    int bits = n[1] > 0 ? n[1] - 1 : 0;
    int modifiers = (bits & 1 ? KEY_SHIFT & 2 : 0) | (bits & 2 ? KEY_ALT : 0)
                  | (bits & 4 ? KEY_CTRL : 0);
    switch (c) {
        case 'A': special(0x48, modifiers); break;      // up
        case 'B': special(0x50, modifiers); break;      // down
        case 'C': special(0x4D, modifiers); break;      // right
        case 'D': special(0x4B, modifiers); break;      // left
        case 'H': special(0x47, modifiers); break;      // Home
        case 'F': special(0x4F, modifiers); break;      // End
        case 'P':                                       // F1 to F4
        case 'Q':
        case 'R':
        case 'S': special(0x3B + c - 'P', modifiers); break;
        case 'Z': set(0x0F, 0, KEY_SHIFT & 2); break;   // Shift+Tab
        case '~':
            if (n[0] < (int)sizeof numbered && numbered[n[0]])
                special(numbered[n[0]], modifiers);
    }
}

static void escape(void)
{
    int c = next_char();
    if (c < 0) {
        set(0x01, 0x1B, 0);
    } else if (c == '[') {
        control_sequence();
    } else if (c == 'O') {                              // F1 to F4, arrows
        c = next_char();
        if (c >= 'P' && c <= 'S') special(0x3B + c - 'P', 0);
        if (c == 'A') special(0x48, 0);
        if (c == 'B') special(0x50, 0);
        if (c == 'C') special(0x4D, 0);
        if (c == 'D') special(0x4B, 0);
        if (c == 'H') special(0x47, 0);
        if (c == 'F') special(0x4F, 0);
        if (c < 0) set(letter_scan('o'), 0, KEY_ALT);
    } else if (letter_scan(c)) {                        // Alt sends ESC
        set(letter_scan(c), 0, KEY_ALT);
    } else if (c >= '1' && c <= '9') {
        set(0x78 + c - '1', 0, KEY_ALT);
    } else if (c == '0') {
        set(0x81, 0, KEY_ALT);
    } else if (c == 0x7F) {
        set(0x0E, 0, KEY_ALT);
    } else {                                            // two keys, typed quickly
        set(0x01, 0x1B, 0);
        if (c != 0x1B) later = c;
    }
}

// From now on the BDOS reports Ctrl-C instead of ending the program
static void take_break(void)
{
    static int started = 0;
    if (started) return;
    started = 1;
    bdos_call(0x33, BREAK_HANDLE);
}

int key_break(void)
{
    take_break();
    if (waiting && (key & 0xFF) == CTRL_C) {
        waiting = 0;
        return 1;
    }
    if (!bdos_call(0x33, BREAK_QUERY)) return 0;
    bdos_call(0x33, BREAK_CLEAR);
    return 1;
}

int key_ready(void)
{
    take_break();
    if (waiting) return 1;
    if (bdos_call(0x33, BREAK_QUERY)) {
        bdos_call(0x33, BREAK_CLEAR);
        set(letter_scan('c'), CTRL_C, KEY_CTRL);
        return 1;
    }
    if (!input_ready()) return 0;

    int c = later >= 0 ? later : (int)bdos_call(0x08, 0);
    later = -1;
    if (c == 0x1B) {
        escape();                   // an unknown sequence is dropped
    } else if (c == 0x7F || c == '\b') {
        set(0x0E, '\b', 0);
    } else if (c == '\r') {
        set(0x1C, c, 0);
    } else if (c == '\t') {
        set(0x0F, c, 0);
    } else if (c == CTRL_C) {
        bdos_call(0x33, BREAK_CLEAR);
        set(letter_scan('c'), CTRL_C, KEY_CTRL);
    } else if (c < ' ') {
        set(letter_scan(c + '@'), c, KEY_CTRL);
    } else {
        set(letter_scan(c), c, c >= 'A' && c <= 'Z' ? KEY_SHIFT & 2 : 0);
    }
    return waiting;
}

unsigned key_read(void)
{
    while (!key_ready())
        ;
    waiting = 0;
    return key;
}

int key_shift(void)
{
    return key_ready() ? shift : 0;
}
