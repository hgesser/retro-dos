// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// terminal.c: a terminal like the console of Linux. See console_codes(4) in the manual
// of Linux, and ECMA-48
//
// It keeps its own copy of the screen. terminal_show() only prints what is different, so
// our console and a terminal on the serial port do not have to know the sequences

#include <stdio.h>
#include <string.h>
#include "cp437.h"
#include "screen.h"
#include "terminal.h"

#define W SCREEN_WIDTH
#define H SCREEN_HEIGHT

typedef uint16_t cells[H][W];           // like screen[][]

static cells now;                       // what should be visible
static cells other;                     // the usual screen during ESC[?1049h
static int   alternate;
static int   changed;

// ---- Colors ----

#define NORMAL 0x07

static const uint8_t from_ansi[8] = { 0, 4, 2, 6, 1, 5, 3, 7 };

static struct style {
    uint8_t fg, bg;                     // of the PC, 0 to 15
    uint8_t bold, dim, underline, reverse, hidden;
    uint8_t mixed;                      // color is only similar to the wanted one
    uint8_t symbols;                    // ESC[11m: bytes are characters of the PC
    uint8_t set, graphic[2];            // ESC ( 0 and ESC ) 0: letters are lines
} style;

static const struct style usual = { .fg = 7 };

static uint16_t attribute(void)
{
    uint8_t f = style.fg, b = style.bg;
    if (style.bold || (style.underline && f == 7)) f |= 8;
    else if (style.dim && f == 7) f = 8;
    if (style.mixed && f == b) f = b == 7 || b > 8 ? 0 : 15;
    if (style.hidden) f = b;
    return (style.reverse ? f << 4 | b : b << 4 | f) << 8;
}

// The most similar color of the PC
static uint8_t similar(int r, int g, int b)
{
    static const uint8_t palette[16][3] = {
        {   0,   0,   0 }, {   0,   0, 170 }, {   0, 170,   0 }, {   0, 170, 170 },
        { 170,   0,   0 }, { 170,   0, 170 }, { 170,  85,   0 }, { 170, 170, 170 },
        {  85,  85,  85 }, {  85,  85, 255 }, {  85, 255,  85 }, {  85, 255, 255 },
        { 255,  85,  85 }, { 255,  85, 255 }, { 255, 255,  85 }, { 255, 255, 255 },
    };
    int best = 0, distance = 1 << 30;
    for (int i = 0; i < 16; i++) {
        int x = palette[i][0] - r, y = palette[i][1] - g, z = palette[i][2] - b;
        int d = x * x + y * y + z * z;
        if (d < distance) distance = d, best = i;
    }
    return best;
}

// One of the 256 colors of xterm: 16 usual ones, a cube with 6 steps, and grays
static uint8_t from_256(int n)
{
    if (n < 0 || n > 255) n = 7;
    if (n < 16) return from_ansi[n & 7] | (n & 8);
    if (n >= 232) return similar(8 + 10 * (n - 232), 8 + 10 * (n - 232), 8 + 10 * (n - 232));
    n -= 16;
    int r = n / 36, g = n / 6 % 6, b = n % 6;
    return similar(r ? 55 + 40 * r : 0, g ? 55 + 40 * g : 0, b ? 55 + 40 * b : 0);
}

// ---- Cells ----

static int x, y;                        // cursor
static int wrap;                        // the next character begins a new line
static int top, bottom;                 // these lines move
static uint8_t tabs[W];
static int insert, no_wrap, origin, hidden, application;

static struct saved { int x, y, origin; struct style style; } saved[2];

static int limit(int v, int low, int high)
{
    return v < low ? low : v > high ? high : v;
}

static void clear(int line, int from, int to)       // up to but not including to
{
    // Like Linux: the color of the background, but not reversed
    uint16_t blank = style.bg << 12 | NORMAL << 8 | ' ';
    for (int i = from; i < to; i++) now[line][i] = blank;
}

// Lines that moved up since terminal_show(). To move them on the screen, too, is much
// less to print
static struct { int top, bottom, count; } moved;

static void show_moved(void)
{
    // If nothing of it is left, the lines only have to be printed
    if (moved.count <= moved.bottom - moved.top)
        for (int i = 0; i < moved.count; i++)
            screen_scroll(moved.top, moved.bottom, NORMAL);
    moved.count = 0;
}

static void move_up(int first, int last, int count)
{
    count = limit(count, 0, last - first + 1);
    if (count == 0) return;
    if (moved.count && (moved.top != first || moved.bottom != last)) show_moved();
    moved.top = first;
    moved.bottom = last;
    if (moved.count <= H) moved.count += count;
    memmove(now[first], now[first + count], (last - first + 1 - count) * sizeof now[0]);
    for (int i = last - count + 1; i <= last; i++) clear(i, 0, W);
}

static void move_down(int first, int last, int count)
{
    count = limit(count, 0, last - first + 1);
    memmove(now[first + count], now[first], (last - first + 1 - count) * sizeof now[0]);
    for (int i = first; i < first + count; i++) clear(i, 0, W);
}

static void line_feed(void)
{
    if (y == bottom) move_up(top, bottom, 1);
    else if (y < H - 1) y++;
}

static void go(int column, int line)
{
    int low = origin ? top : 0, high = origin ? bottom : H - 1;
    x = limit(column, 0, W - 1);
    y = limit(line + low, low, high);
    wrap = 0;
}

static void insert_cells(int count)
{
    count = limit(count, 0, W - x);
    memmove(&now[y][x + count], &now[y][x], (W - x - count) * sizeof now[0][0]);
    clear(y, x, x + count);
}

static uint8_t last_char = ' ';         // for ESC[b

static void put_cell(uint8_t c)
{
    if (wrap) {
        x = wrap = 0;
        line_feed();
    }
    if (insert) insert_cells(1);
    now[y][x] = attribute() | c;
    last_char = c;
    if (x < W - 1) x++;
    else wrap = !no_wrap;
}

// ---- Characters ----

struct range { uint32_t first, last; };

static int contains(const struct range *r, int count, uint32_t u)
{
    for (int i = 0; i < count; i++)
        if (u >= r[i].first && u <= r[i].last) return 1;
    return 0;
}

static int width(uint32_t u)
{
    // Accents that belong to the letter before, and others that nobody sees
    static const struct range none[] = {
        { 0x300, 0x36F }, { 0x483, 0x489 }, { 0x200B, 0x200F }, { 0x202A, 0x202E },
        { 0x2060, 0x2064 }, { 0x20D0, 0x20F0 }, { 0xFE00, 0xFE0F }, { 0xFEFF, 0xFEFF },
        { 0xE0100, 0xE01EF },
    };
    // From East Asia, and pictures
    static const struct range two[] = {
        { 0x1100, 0x115F }, { 0x231A, 0x231B }, { 0x23E9, 0x23EC }, { 0x26A1, 0x26A1 },
        { 0x2705, 0x2705 }, { 0x274C, 0x274C }, { 0x2B50, 0x2B50 }, { 0x2E80, 0x303E },
        { 0x3041, 0xA4CF }, { 0xAC00, 0xD7A3 }, { 0xF900, 0xFAFF }, { 0xFE30, 0xFE6F },
        { 0xFF00, 0xFF60 }, { 0xFFE0, 0xFFE6 }, { 0x1F300, 0x1F64F }, { 0x1F680, 0x1F6FF },
        { 0x1F900, 0x1FAFF }, { 0x20000, 0x3FFFD },
    };
    if (u < 0x300) return 1;
    if (contains(none, sizeof none / sizeof *none, u)) return 0;
    return contains(two, sizeof two / sizeof *two, u) ? 2 : 1;
}

// A character of the PC that looks similar
static uint8_t to_cp437(uint32_t u)
{
    static const struct { uint16_t from; char to; } others[] = {
        { 0x2010, '-' }, { 0x2011, '-' }, { 0x2012, '-' }, { 0x2013, '-' }, { 0x2014, '-' },
        { 0x2015, '-' }, { 0x2018, '\'' }, { 0x2019, '\'' }, { 0x201A, ',' }, { 0x201C, '"' },
        { 0x201D, '"' }, { 0x201E, '"' }, { 0x2026, '.' }, { 0x2039, '<' }, { 0x203A, '>' },
        { 0x20AC, 'E' }, { 0x2212, '-' }, { 0x2215, '/' }, { 0x2217, '*' }, { 0x2260, '#' },
        { 0x23BA, '\xC4' }, { 0x23BB, '\xC4' }, { 0x23BC, '\xC4' }, { 0x23BD, '_' },
        { 0x2500, '\xC4' }, { 0x2501, '\xC4' }, { 0x2503, '\xB3' }, { 0x2504, '\xC4' },
        { 0x2506, '\xB3' }, { 0x2508, '\xC4' }, { 0x250A, '\xB3' }, { 0x250F, '\xDA' },
        { 0x2513, '\xBF' }, { 0x2517, '\xC0' }, { 0x251B, '\xD9' }, { 0x2523, '\xC3' },
        { 0x252B, '\xB4' }, { 0x2533, '\xC2' }, { 0x253B, '\xC1' }, { 0x254B, '\xC5' },
        { 0x256D, '\xDA' }, { 0x256E, '\xBF' }, { 0x256F, '\xD9' }, { 0x2570, '\xC0' },
        { 0x2574, '\xC4' }, { 0x2576, '\xC4' }, { 0x2578, '\xC4' }, { 0x257A, '\xC4' },
        { 0x25AA, '\xFE' }, { 0x25B3, '\x1E' }, { 0x25BD, '\x1F' },
        { 0x25CF, '*' }, { 0x25C6, '\x04' }, { 0x2713, '\xFB' }, { 0x2714, '\xFB' },
        { 0x2717, 'x' }, { 0x2718, 'x' }, { 0x276F, '>' }, { 0x279C, '\x1A' },
    };
    // C0 to FF without those that the PC has
    static const char latin[] = "AAAA??\?\?E?EEIIIID?OOOO?xOUUU?YT?"
                                "???a????????????d???\?o??o????yty";
    _Static_assert(sizeof latin == 64 + 1, "one for each character");
    if (u >= 0x20 && u < 0x7F) return u;
    uint8_t c = cp437_from_unicode(u);
    if (c) return c;
    if (u == 0xA0) return ' ';
    if (u >= 0xC0 && u <= 0xFF) return latin[u - 0xC0];
    if (u >= 0x2800 && u <= 0x28FF) return u == 0x2800 ? ' ' : 0xB0;    // Braille
    for (unsigned i = 0; i < sizeof others / sizeof *others; i++)
        if (others[i].from == u) return others[i].to;
    return '?';
}

// Letters as lines, 60 to 7E
static const uint8_t graphic[31] = {
    0x04, 0xB1, '?',  '?',  '?',  '?',  0xF8, 0xF1, '?',  '?',  0xD9, 0xBF, 0xDA, 0xC0, 0xC5,
    0xC4, 0xC4, 0xC4, 0xC4, '_',  0xC3, 0xB4, 0xC1, 0xC2, 0xB3, 0xF3, 0xF2, 0xE3, '#',  0x9C,
    0xFA,
};

// UTF-8. state: the bits so far, and above them how many bytes are missing. Returns the
// character, or one of these
#define MORE   0xFFFFFFFF               // not complete yet
#define BROKEN 0x80000000               // before this byte something was not complete

static uint32_t decode(uint8_t c, uint32_t *state)
{
    uint32_t missing = *state >> 24, bits = *state & 0xFFFFFF, broken = 0;
    if ((c & 0xC0) == 0x80) {
        if (missing == 0) return 0xFFFD;
        bits = bits << 6 | (c & 0x3F);
        *state = --missing << 24 | bits;
        if (missing) return MORE;
        *state = 0;
        return bits;
    }
    if (missing) broken = BROKEN;
    *state = 0;
    if (c < 0x80) return c | broken;
    if (c < 0xC2 || c > 0xF4) return 0xFFFD | broken;
    missing = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
    *state = missing << 24 | (c & (0x3F >> missing));
    return MORE;
}

static void put_unicode(uint32_t u)
{
    int n = width(u);
    if (n == 0) return;
    if (n == 2 && x == W - 1 && !wrap && !no_wrap) wrap = 1;    // does not fit there
    put_cell(to_cp437(u));
    if (n == 2) put_cell(' ');
}

size_t terminal_convert(char *to, const char *from, size_t size, uint32_t *state)
{
    size_t n = 0;
    for (size_t i = 0; i < size; i++) {
        uint32_t u = decode(from[i], state);
        if (u == MORE) continue;
        u &= ~BROKEN;
        if (u < 0x20 || u == 0x7F) to[n++] = u;
        else if (width(u))         to[n++] = to_cp437(u);
    }
    return n;
}

// ---- Answers ----

static char     answers[128];
static unsigned answer_count;

static void answer(const char *s)
{
    size_t n = strlen(s);
    if (answer_count + n > sizeof answers) return;
    memcpy(answers + answer_count, s, n);
    answer_count += n;
}

int terminal_has_answer(void)
{
    return answer_count > 0;
}

size_t terminal_answer(char *data, size_t room)
{
    size_t n = answer_count < room ? answer_count : room;
    memcpy(data, answers, n);
    answer_count -= n;
    memmove(answers, answers + n, answer_count);
    return n;
}

// ---- Sequences ----

#define MAX_PARAMS 32

static enum { TEXT, ESCAPE, CHOICE, SEQUENCE, STRING, STRING_END, PALETTE } state;
static uint32_t utf8;
static int  params[MAX_PARAMS], count;  // -1 = not given
static char prefix, between;            // '?' in ESC[?25h, ' ' in ESC[2 q
static int  rest;                       // of PALETTE

static void save(void)
{
    saved[alternate] = (struct saved){ x, y, origin, style };
}

static void restore(void)
{
    struct saved *s = &saved[alternate];
    x = s->x;
    y = s->y;
    origin = s->origin;
    style = s->style;
    wrap = 0;
}

static void set_alternate(int on, int cursor)
{
    if (on == alternate) return;
    if (on && cursor) save();
    cells t;
    memcpy(t, now, sizeof t);
    memcpy(now, other, sizeof t);
    memcpy(other, t, sizeof t);
    alternate = on;
    if (on) for (int i = 0; i < H; i++) clear(i, 0, W);
    if (!on && cursor) restore();
    wrap = 0;
}

static void reset(void)
{
    set_alternate(0, 0);
    style = usual;
    top = 0;
    bottom = H - 1;
    x = y = wrap = insert = no_wrap = origin = hidden = application = 0;
    for (int i = 0; i < W; i++) tabs[i] = i % 8 == 0;
    saved[0] = saved[1] = (struct saved){ .style = usual };
}

// 38;5;n or 38;2;r;g;b. Returns how many parameters belong to it after the first one
static int mixed_color(const int *p, int n, uint8_t *color)
{
    if (n >= 3 && p[1] == 5) {
        *color = from_256(p[2]);
        style.mixed = 1;
        return 2;
    }
    if (n >= 5 && p[1] == 2) {
        *color = similar(limit(p[2], 0, 255), limit(p[3], 0, 255), limit(p[4], 0, 255));
        style.mixed = 1;
        return 4;
    }
    return n;
}

static void set_style(void)
{
    for (int i = 0; i < count; i++) {
        int p = params[i];
        switch (p) {
            case -1:
            case 0: {
                struct style s = usual;
                s.set = style.set;
                memcpy(s.graphic, style.graphic, sizeof s.graphic);
                style = s;
                break;
            }
            case 1:  style.bold = 1;                            break;
            case 2:  style.dim = 1;                             break;
            case 4:  style.underline = 1;                       break;
            case 7:  style.reverse = 1;                         break;
            case 8:  style.hidden = 1;                          break;
            case 10: style.symbols = 0;                         break;
            case 11: style.symbols = 1;                         break;
            case 21:
            case 22: style.bold = style.dim = 0;                break;
            case 24: style.underline = 0;                       break;
            case 27: style.reverse = 0;                         break;
            case 28: style.hidden = 0;                          break;
            case 38: i += mixed_color(&params[i], count - i, &style.fg);    break;
            case 39: style.fg = 7;                              break;
            case 48: i += mixed_color(&params[i], count - i, &style.bg);    break;
            case 49: style.bg = 0;                              break;
            default:
                if (p >= 30 && p <= 37)   style.fg = from_ansi[p - 30];
                if (p >= 40 && p <= 47)   style.bg = from_ansi[p - 40];
                if (p >= 90 && p <= 97)   style.fg = from_ansi[p - 90] | 8;
                if (p >= 100 && p <= 107) style.bg = from_ansi[p - 100] | 8;
        }
    }
}

static void set_mode(int on)
{
    for (int i = 0; i < count; i++) {
        int p = params[i];
        if (prefix == 0 && p == 4) insert = on;
        if (prefix != '?') continue;
        switch (p) {
            case 1:    application = on;            break;
            case 6:    origin = on; go(0, 0);       break;
            case 7:    no_wrap = !on; wrap = 0;     break;
            case 25:   hidden = !on;                break;
            case 47:
            case 1047: set_alternate(on, 0);        break;
            case 1048: if (on) save(); else restore();  break;
            case 1049: set_alternate(on, 1);        break;
        }
    }
}

static void next_tab(int n)
{
    while (n-- > 0 && x < W - 1)
        do x++; while (x < W - 1 && !tabs[x]);
}

static void run_sequence(char c)
{
    int p = params[0], n = limit(p, 1, 10000), low, high;
    char s[32];

    if (between) return;                // cursor shapes and the like
    if (c == 'h' || c == 'l') {
        set_mode(c == 'h');
        return;
    }
    if (prefix) return;
    if (c != 'm') wrap = 0;
    // The cursor does not leave the lines that move, if it is there
    low  = y >= top ? top : 0;
    high = y <= bottom ? bottom : H - 1;
    switch (c) {
        case 'm': set_style();                                      break;
        case 'A': y = limit(y - n, low, high);                      break;
        case 'B':
        case 'e': y = limit(y + n, low, high);                      break;
        case 'C':
        case 'a': x = limit(x + n, 0, W - 1);                       break;
        case 'D': x = limit(x - n, 0, W - 1);                       break;
        case 'E': y = limit(y + n, low, high); x = 0;               break;
        case 'F': y = limit(y - n, low, high); x = 0;               break;
        case 'G':
        case '`': x = limit(n - 1, 0, W - 1);                       break;
        case 'd': go(x, n - 1);                                     break;
        case 'H':
        case 'f': go(count > 1 ? params[1] - 1 : 0, n - 1);         break;
        case 'I': next_tab(n);                                      break;
        case 'Z':
            while (n-- > 0 && x > 0)
                do x--; while (x > 0 && !tabs[x]);
            break;
        case 'J':
            if (p <= 0) clear(y, x, W);
            if (p == 1) clear(y, 0, x + 1);
            for (int i = 0; i < H; i++)
                if (p >= 2 || (p == 1 ? i < y : i > y)) clear(i, 0, W);
            break;
        case 'K':
            if (p <= 2) clear(y, p > 0 ? 0 : x, p == 1 ? x + 1 : W);
            break;
        case 'X': clear(y, x, limit(x + n, 0, W));                  break;
        case '@': insert_cells(n);                                  break;
        case 'P':
            n = limit(n, 0, W - x);
            memmove(&now[y][x], &now[y][x + n], (W - x - n) * sizeof now[0][0]);
            clear(y, W - n, W);
            break;
        case 'L':
            if (y >= top && y <= bottom) move_down(y, bottom, n), x = 0;
            break;
        case 'M':
            if (y >= top && y <= bottom) move_up(y, bottom, n), x = 0;
            break;
        case 'S': move_up(top, bottom, n);                          break;
        case 'T': if (count < 2) move_down(top, bottom, n);         break;
        case 'b':
            for (n = limit(n, 1, W * H); n > 0; n--) put_cell(last_char);
            break;
        case 'c': if (p <= 0) answer("\x1b[?6c");                   break;
        case 'n':
            if (p == 5) answer("\x1b[0n");
            if (p == 6) {
                snprintf(s, sizeof s, "\x1b[%d;%dR", y - (origin ? top : 0) + 1, x + 1);
                answer(s);
            }
            break;
        case 'g':
            if (p <= 0) tabs[x] = 0;
            if (p == 3) memset(tabs, 0, sizeof tabs);
            break;
        case 'r':
            low  = n - 1;
            high = count > 1 && params[1] > 0 ? limit(params[1], 1, H) - 1 : H - 1;
            if (low >= high) break;
            top = low;
            bottom = high;
            go(0, 0);
            break;
        case 's': save();                                           break;
        case 'u': restore();                                        break;
    }
}

// Characters below 32. They also have an effect inside a sequence
static void control(uint8_t c)
{
    switch (c) {
        case '\b': if (x > 0) x--; wrap = 0;    break;
        case '\t': next_tab(1); wrap = 0;       break;
        case '\n':
        case '\v':
        case '\f': wrap = 0; line_feed();       break;
        case '\r': x = wrap = 0;                break;
        case 0x0E: style.set = 1;               break;
        case 0x0F: style.set = 0;               break;
        case 0x18:                              // cancelled
        case 0x1A: state = TEXT;                break;
        case 0x1B: state = ESCAPE; between = 0; break;
    }
}

static void after_escape(uint8_t c)
{
    state = TEXT;
    switch (c) {
        case '[':
            state = SEQUENCE;
            count = 1;
            params[0] = -1;
            prefix = between = 0;
            break;
        case ']':
        case 'P':
        case 'X':
        case '^':
        case '_': state = STRING; rest = c == ']'; break;
        case '7': save();                       break;
        case '8': restore();                    break;
        case 'D': wrap = 0; line_feed();        break;
        case 'E': x = wrap = 0; line_feed();    break;
        case 'H': tabs[x] = 1;                  break;
        case 'M':
            wrap = 0;
            if (y == top) move_down(top, bottom, 1);
            else if (y > 0) y--;
            break;
        case 'c':
            reset();
            for (int i = 0; i < H; i++) clear(i, 0, W);
            break;
        default:
            if (c >= 0x20 && c < 0x30) {
                state = CHOICE;
                between = c;
            }
    }
}

static void in_sequence(uint8_t c)
{
    int *p = &params[count - 1];
    if (c >= '0' && c <= '9') {
        if (*p < 0) *p = 0;
        if (*p < 10000) *p = *p * 10 + c - '0';
    } else if (c == ';' || c == ':') {
        if (count < MAX_PARAMS) count++;
        params[count - 1] = -1;
    } else if (c >= '<' && c <= '?') {
        prefix = c;
    } else if (c < 0x30) {
        between = c;
    } else if (c < 0x7F) {
        state = TEXT;
        run_sequence(c);
    } else if (c > 0x7F) {
        state = TEXT;
    }
}

static void put_byte(uint8_t c)
{
    if (state == STRING || state == STRING_END) {
        if (state == STRING_END && c == '\\') state = TEXT;
        else if (state == STRING_END) after_escape(c);
        else if (c == 0x1B) state = STRING_END;
        else if (c == '\a' || c == 0x18 || c == 0x1A) state = TEXT;
        // Only Linux: ESC ] P with 7 digits, without an end, and ESC ] R
        else if (rest && c == 'P') state = PALETTE, rest = 7;
        else if (rest && c == 'R') state = TEXT;
        else rest = 0;
        return;
    }
    if (state == PALETTE && c >= 0x20) {
        if (--rest == 0) state = TEXT;
        return;
    }
    if (c < 0x20 && !(style.symbols && state == TEXT && c && !strchr("\b\n\r\x0E\x0F\x1B", c))) {
        utf8 = 0;
        control(c);
        return;
    }
    switch (state) {
        case ESCAPE:
            after_escape(c);
            return;
        case CHOICE:                            // a set of characters
            if (c < 0x30) return;
            if (between == '(') style.graphic[0] = c == '0';
            if (between == ')') style.graphic[1] = c == '0';
            state = TEXT;
            return;
        case SEQUENCE:
            in_sequence(c);
            return;
        default:
            break;
    }
    if (style.symbols) {
        put_cell(c);
        return;
    }
    if (style.graphic[style.set] && c >= 0x60 && c < 0x7F) {
        put_cell(graphic[c - 0x60]);
        return;
    }
    uint32_t u = decode(c, &utf8);
    if (u == MORE) return;
    if (u & BROKEN) put_unicode(0xFFFD);
    u &= ~BROKEN;
    if (u != 0x7F && (u < 0x80 || u >= 0xA0)) put_unicode(u);
}

// ---- For others ----

void terminal_write(const char *data, size_t size)
{
    for (size_t i = 0; i < size; i++) put_byte(data[i]);
    changed = 1;
}

int terminal_changed(void)
{
    return changed;
}

int terminal_cursor_keys(void)
{
    return application;
}

void terminal_show(void)
{
    show_moved();
    memcpy(screen, now, sizeof now);
    screen_cursor(x, y, !hidden);
    screen_update();
    changed = 0;
}

void terminal_start(void)
{
    int cursor = screen_read(now);
    memset(other, 0, sizeof other);
    alternate = 0;
    reset();
    y = limit(cursor >> 8, 0, H - 1);
    x = limit(cursor & 0xFF, 0, W - 1);
    clear(y, x, W);                     // black: from here on it is the other computer
    for (int i = y + 1; i < H; i++) clear(i, 0, W);
    state = TEXT;
    utf8 = answer_count = moved.count = 0;
    changed = 1;
}

void terminal_end(void)
{
    set_alternate(0, 1);
    hidden = origin = 0;
    top = 0;
    bottom = H - 1;
    // Continue below everything that is there, also after a program with a full screen
    int last = H - 1;
    while (last > y && (now[last][0] & 0xFF) == ' '
           && memcmp(&now[last][0], &now[last][1], (W - 1) * sizeof now[0][0]) == 0) last--;
    if (last > y || x > 0) {
        y = last;
        x = 0;
        line_feed();
    }
    terminal_show();
    screen_leave();
    printf("\x1b[J");                   // in the usual color
    fflush(stdout);
}
