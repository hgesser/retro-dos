// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// keymap.c: keyboard layouts
//
// To add a layout, copy one below, and add its name to tools/keyb/keyb.c and to
// man/*/keyb.1. Characters that code page 437 does not have, such as the euro sign, stay
// blank

#include "keymap.h"

#define ACUTE      "\1"
#define GRAVE      "\2"
#define CIRCUMFLEX "\3"
#define DIAERESIS  "\4"

// The keys in the order of their numbers: 4 to 29 have the letters of an American
// keyboard, 30 to 39 the digits from 1 to 0, 40 to 44 are the ones in CONTROL, 45 to 56
// the others from right of the 0 to left of the right Shift. 49 and 50 are the same key
// in different places. The last one is 100, next to the left Shift. Space = nothing there
#define KEYS       54
#define CONTROL    "\r\x1b\x7f\t "      // Enter, Esc, Backspace, Tab, Space
#define NO_CONTROL "     "
#define NO_LETTERS "                          "

struct layout {
    char name[4];
    char plain[KEYS + 1], shifted[KEYS + 1], altgr[KEYS + 1];
    char keypad_point;
    char shift_lock;            // Caps Lock works for all keys, not only for letters
};

static const struct layout layouts[] = {
    {
        .name    = "us",
        .plain   = "abcdefghijklmnopqrstuvwxyz" "1234567890" CONTROL
                   "-=[]\\\\;'`,./" "\\",
        .shifted = "ABCDEFGHIJKLMNOPQRSTUVWXYZ" "!@#$%^&*()" CONTROL
                   "_+{}||:\"~<>?" "|",
        .altgr   = "",
        .keypad_point = '.'
    }, {
        .name    = "uk",
        .plain   = "abcdefghijklmnopqrstuvwxyz" "1234567890" CONTROL
                   "-=[]##;'`,./" "\\",
        .shifted = "ABCDEFGHIJKLMNOPQRSTUVWXYZ" "!\"£$%^&*()" CONTROL
                   "_+{}~~:@¬<>?" "|",
        .altgr   = "",
        .keypad_point = '.'
    }, {
        .name    = "gr",
        .plain   = "abcdefghijklmnopqrstuvwxzy" "1234567890" CONTROL
                   "ß" ACUTE "ü+##öä" CIRCUMFLEX ",.-" "<",
        .shifted = "ABCDEFGHIJKLMNOPQRSTUVWXZY" "!\" $%&/()=" CONTROL
                   "?" GRAVE "Ü*''ÖÄ°;:_" ">",
        .altgr   = "            µ   @         " " ²    {[]}" NO_CONTROL
                   "\\  ~        " "|",
        .keypad_point = ','
    }, {
        .name    = "fr",
        .plain   = "qbcdefghijkl,noparstuvzxyw" "&é\"'(-è_çà" CONTROL
                   ")=" CIRCUMFLEX "$**mù²;:!" "<",
        .shifted = "QBCDEFGHIJKL?NOPARSTUVZXYW" "1234567890" CONTROL
                   "°+" DIAERESIS "£µµM% ./ " ">",
        .altgr   = NO_LETTERS " ~#{[|`\\^@" NO_CONTROL
                   "]}          " " ",
        .keypad_point = '.',
        .shift_lock   = 1
    }
};
#define LAYOUTS (sizeof layouts / sizeof *layouts)

const struct layout *const layout_us = &layouts[0];

const struct layout *layout_find(const char *name)
{
    for (unsigned i = 0; i < LAYOUTS; i++) {
        const char *a = layouts[i].name, *b = name;
        while (*a && *a == (*b >= 'A' && *b <= 'Z' ? *b + 'a' - 'A' : *b)) a++, b++;
        if (!*a && !*b) return &layouts[i];
    }
    return 0;
}

const char *layout_name(const struct layout *l)
{
    return l->name;
}

// Numeric keypad, keys 84 to 99
static const char keypad[] = "/*-+\r1234567890";

// Place in the strings, -1 = not in there
static int place(uint8_t key)
{
    if (key == 100) return KEYS - 1;
    return key >= 4 && key <= 56 ? key - 4 : -1;
}

static int is_letter(char small, char large)
{
    static const char other[] = "äöü", other_large[] = "ÄÖÜ";
    if (small >= 'a' && small <= 'z') return large == small - 'a' + 'A';
    for (int i = 0; other[i]; i++)
        if (small == other[i]) return large == other_large[i];
    return 0;
}

char layout_char(const struct layout *l, uint8_t key, int shift, int caps_lock)
{
    if (key >= 84 && key <= 98) return keypad[key - 84];
    if (key == 99) return l->keypad_point;
    int i = place(key);
    if (i < 0) return 0;
    if (caps_lock && (l->shift_lock || is_letter(l->plain[i], l->shifted[i])))
        shift = !shift;
    char c = shift ? l->shifted[i] : l->plain[i];
    return c == ' ' && key != 44 ? 0 : c;
}

char layout_altgr(const struct layout *l, uint8_t key)
{
    int i = place(key);
    return i < 0 || l->altgr[i] == ' ' ? 0 : l->altgr[i];
}

// ---- Accents ----

char accent_alone(char accent)
{
    return "'`^\""[accent - 1];     // code page 437 has no acute accent of its own
}

char accent_with(char accent, char c)
{
    static const struct {
        const char *without, *with;
    } table[] = {
        { "aeiouE",    "áéíóúÉ" },
        { "aeiou",     "àèìòù" },
        { "aeiou",     "âêîôû" },
        { "aeiouyAOU", "äëïöüÿÄÖÜ" }
    };
    const char *from = table[accent - 1].without;
    for (int i = 0; from[i]; i++)
        if (from[i] == c) return table[accent - 1].with[i];
    return 0;
}
