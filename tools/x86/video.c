// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// video.c: the text screen of the PC, that is int 10h and the memory at B800h
//
// Our console has 80 x 30 cells, a PC has 80 x 25. There are two states:
//
// - At first the program simply prints to the console like all the others. The
//   memory at B800h shows the last 25 lines in use
// - As soon as it writes there itself, or moves the cursor with int 10h, it gets
//   a screen of its own with 25 lines (full = 1). Now the memory is what counts.
//   We compare it regularly with what is visible and print the differences

#include <libintl.h>
#include <string.h>
#include <time.h>
#include "util.h"
#include "x86.h"

#define COLUMNS 80
#define ROWS    25
#define CONSOLE_ROWS 30

#define VIDEO_SEGMENT 0xB800
#define PAGE_SIZE 0x1000                // bytes of a page, there are eight
#define NORMAL    0x07                  // color: gray on black
#define BLANK     (NORMAL << 8 | ' ')
#define CONSOLE_NORMAL 0x1F             // that of our console

// Variables of the BIOS
#define BDA_MODE        0x49
#define BDA_COLUMNS     0x4A
#define BDA_PAGE_SIZE   0x4C
#define BDA_PAGE_START  0x4E
#define BDA_CURSOR      0x50            // for every page: column, row
#define BDA_SHAPE       0x60
#define BDA_PAGE        0x62
#define BDA_PORT        0x63
#define BDA_ROWS        0x84
#define BDA_HEIGHT      0x85

static int      full = 0;               // see above
static int      graphics = 0;           // nothing of it is visible
static int      dos_colors = 0;         // was it cleared in gray on black?
static int      blinking = 1;           // bit 7 of the color: or bright
static uint16_t shown[ROWS * COLUMNS];  // what is visible
static uint8_t  crtc[256], crtc_index;  // registers of the graphics chip

// Images of the characters. As on a VGA card, they are at A000h, 32 bytes for
// each, as soon as a program switches there by a register
#define FONT_SEGMENT 0xA000
#define GLYPH 16                        // bytes in use
#define FONT_COPY 0xE100                // segment, for programs that ask for them
static uint8_t  usual[256 * GLYPH], current[256 * GLYPH];
static uint8_t  sequencer_index;
static int      font_open = 0;          // the program is changing it now
static int      font_changed = 0;       // to be compared

// The console: position (-1 = unknown), color, is the cursor visible?
static int at = -1, color = -1, visible = 1;

// ---- Output with ANSI sequences ----

static char buf[512];
static unsigned used = 0;

static void send(void)
{
    if (used > 0) bdos_call3(0x40, HANDLE_ERR, (uint64_t)buf, used);
    used = 0;
}

static void add(const char *s, unsigned n)
{
    if (used + n > sizeof buf) send();
    memcpy(&buf[used], s, n);
    used += n;
}

static void add_text(const char *s)
{
    add(s, strlen(s));
}

static void add_number(unsigned n)
{
    if (n >= 10) add_number(n / 10);
    add((char[]){ '0' + n % 10 }, 1);
}

// ESC[a;b and then the letter
static void sequence(unsigned a, unsigned b, char letter)
{
    add_text("\x1b[");
    add_number(a);
    add_text(";");
    add_number(b);
    add(&letter, 1);
}

static void move_to(int cell)
{
    if (cell == at) return;
    sequence(cell / COLUMNS + 1, cell % COLUMNS + 1, 'H');
    at = cell;
}

static void set_color(int attribute)
{
    static const uint8_t ansi[] = { 0, 4, 2, 6, 1, 5, 3, 7 };
    if (blinking) attribute &= 0x7F;
    if (attribute == color) return;
    color = attribute;
    sequence((attribute & 0x08 ? 90 : 30) + ansi[attribute & 7],
             (attribute & 0x80 ? 100 : 40) + ansi[attribute >> 4 & 7], 'm');
}

// The whole console in one color, also the lines below ours
static void clear_console(int attribute)
{
    color = -1;
    set_color(attribute);
    add_text("\x1b[2J");
    for (int i = 0; i < ROWS * COLUMNS; i++) shown[i] = attribute << 8 | ' ';
}

static void show_cell(int cell, uint16_t value)
{
    uint8_t c = value;
    move_to(cell);
    set_color(value >> 8);
    // These have an effect as control characters, but here we want the symbol
    if (c == 0 || (c >= '\a' && c <= '\r') || c == 0x1B) {
        send();
        bdos_call(0x109, c);
    } else {
        add((char *)&c, 1);
    }
    // At the end of a line, and because a terminal on the serial port does not
    // show the arrows below 32: set the position again
    at = cell % COLUMNS == COLUMNS - 1 || c < ' ' ? -1 : cell + 1;
}

// ---- Memory and cursor ----

static unsigned page(void)              // the visible one
{
    return read8(BDA, BDA_PAGE) & 7;
}

static uint16_t *memory(unsigned nr)
{
    return (uint16_t *)address(VIDEO_SEGMENT, (nr & 7) * PAGE_SIZE);
}

static unsigned cursor_row(unsigned nr)
{
    unsigned row = read8(BDA, BDA_CURSOR + 2 * (nr & 7) + 1);
    return row < ROWS ? row : ROWS - 1;
}

static unsigned cursor_column(unsigned nr)
{
    unsigned column = read8(BDA, BDA_CURSOR + 2 * (nr & 7));
    return column < COLUMNS ? column : COLUMNS - 1;
}

static void set_cursor(unsigned nr, unsigned row, unsigned column)
{
    write8(BDA, BDA_CURSOR + 2 * (nr & 7), column);
    write8(BDA, BDA_CURSOR + 2 * (nr & 7) + 1, row);
    if ((nr & 7) != page()) return;
    unsigned cell = nr * PAGE_SIZE / 2 + row * COLUMNS + column;
    crtc[0x0E] = cell >> 8;
    crtc[0x0F] = cell;
}

// ---- Console -> memory ----

static void refresh(void)
{
    static uint16_t cells[CONSOLE_ROWS * COLUMNS];
    unsigned cursor = bdos_call(0x102, (uint64_t)cells);
    unsigned row = cursor >> 8, column = cursor & 0xFF;
    unsigned first = row >= ROWS ? row - (ROWS - 1) : 0;
    memcpy(shown, &cells[first * COLUMNS], sizeof shown);
    memcpy(memory(page()), shown, sizeof shown);
    set_cursor(page(), row - first, column < COLUMNS ? column : COLUMNS - 1);
    at = color = -1;
}

// ---- Images of the characters ----

static void put_glyph(unsigned c, const uint8_t *image, unsigned height)
{
    for (unsigned i = 0; i < 32; i++)
        write8(FONT_SEGMENT, c * 32 + i, i < height ? image[i] : 0);
    font_changed = 1;
}

static void usual_font(void)
{
    for (int c = 0; c < 256; c++) put_glyph(c, &usual[c * GLYPH], GLYPH);
}

// Pass the changes on to the console
static void send_font(void)
{
    font_changed = 0;
    for (int c = 0; c < 256; c++) {
        const uint8_t *now = address(FONT_SEGMENT, c * 32);
        if (memcmp(now, &current[c * GLYPH], GLYPH) == 0) continue;
        memcpy(&current[c * GLYPH], now, GLYPH);
        bdos_call3(0x107, c, 1, (uint64_t)now);
        // A terminal does not know about it: print these cells again
        for (int i = 0; i < ROWS * COLUMNS; i++)
            if ((shown[i] & 0xFF) == c) shown[i] ^= 0xFFFF;
    }
}

static void character_set(void)             // int 10h, function 11h
{
    switch (AL) {
        case 0x00:                          // images of the program
        case 0x10:
            // Other heights would need another number of lines
            if (BL != 0 || BH > GLYPH || BH < 14) break;
            for (unsigned i = 0; i < cpu.r[CX].x && cpu.r[DX].x + i < 256; i++) {
                uint8_t image[GLYPH];
                for (unsigned y = 0; y < BH; y++)
                    image[y] = read8(cpu.s[ES], cpu.r[BP].x + i * BH + y);
                put_glyph(cpu.r[DX].x + i, image, BH);
            }
            break;
        case 0x04:                          // the usual ones
        case 0x14:
            usual_font();
            break;
        case 0x30:                          // where are they?
            if (BH == 1 || BH == 6) {
                cpu_segment(ES, FONT_COPY);
                cpu.r[BP].x = 0;
            }
            cpu.r[CX].x = GLYPH;
            DL = ROWS - 1;
            break;
    }
}

// ---- Memory -> console ----

static void update(void)
{
    const uint16_t *now = memory(page());
    if (graphics) return;
    if (font_changed && !font_open) send_font();
    if (memcmp(now, shown, sizeof shown) != 0) {
        int blank = (now[0] & 0xFF) == ' ';
        for (int i = 1; blank && i < ROWS * COLUMNS; i++)
            blank = now[i] == now[0];
        if (blank) clear_console(now[0] >> 8);
        for (int i = 0; i < ROWS * COLUMNS; i++) {
            if (now[i] == shown[i]) continue;
            shown[i] = now[i];
            show_cell(i, now[i]);
        }
    }
    // The cursor may be hidden or outside the screen
    int cell = (crtc[0x0E] << 8 | crtc[0x0F]) - page() * PAGE_SIZE / 2;
    int on = cell >= 0 && cell < ROWS * COLUMNS && !(crtc[0x0A] & 0x20)
             && (crtc[0x0A] & 0x1F) <= (crtc[0x0B] & 0x1F);
    if (on) move_to(cell);
    if (on != visible) add_text(on ? "\x1b[?25h" : "\x1b[?25l");
    visible = on;
    send();
}

// A screen with 25 lines for the program. Start with an empty one, because we
// do not know where a terminal on the serial port has which line
static void use_full(void)
{
    if (full) return;
    full = 1;
    clear_console(memory(page())[ROWS * COLUMNS - 1] >> 8);
    sequence(1, ROWS, 'r');
    at = -1;
    update();
}

int video_is_full(void)
{
    return full;
}

// Did the program write to the memory?
static int changed(void)
{
    return !graphics && memcmp(memory(page()), shown, sizeof shown) != 0;
}

void video_poll(void)
{
    static clock_t last = 0;
    if (!full && !changed()) return;
    if (clock() == last) return;                // at most 100 times a second
    use_full();
    update();
    last = clock();
}

// ---- Between the program and the console ----

// The BDOS or another program prints now, starting at the cursor
void video_begin(void)
{
    if (!full && changed()) use_full();
    if (!full) return;
    set_cursor(page(), cursor_row(page()), cursor_column(page()));
    at = -1;
    update();
    unsigned cell = cursor_row(page()) * COLUMNS + cursor_column(page());
    set_color(memory(page())[cell] >> 8);
    send();
}

void video_end(void)
{
    if (!full) {
        refresh();
        return;
    }
    // Another emulator has taken back the lines, or was in the lower ones
    static uint16_t cells[CONSOLE_ROWS * COLUMNS];
    unsigned row = bdos_call(0x102, (uint64_t)cells) >> 8;
    refresh();
    if (row >= ROWS) {
        full = 0;
        use_full();
        return;
    }
    sequence(1, ROWS, 'r');
    at = -1;
    visible = -1;
    // After a program, the kernel goes back to the usual images
    memcpy(current, usual, sizeof current);
    font_changed = 1;
    update();
}

void video_leave(void)
{
    if (!full && changed()) use_full();
    if (!full) return;
    graphics = 0;
    // What was cleared in the normal color of DOS gets that of our console
    // again, otherwise the next lines would look patchy
    uint16_t *m = memory(page());
    for (int i = 0; i < ROWS * COLUMNS; i++)
        if (m[i] >> 8 == NORMAL) m[i] = CONSOLE_NORMAL << 8 | (m[i] & 0xFF);
    video_begin();
    add_text("\x1b[0m");
    sequence(ROWS + 1, 1, 'H');
    add_text("\x1b[J\x1b[r");
    at = -1;
    move_to(cursor_row(page()) * COLUMNS + cursor_column(page()));
    add_text("\x1b[?25h");
    send();
    full = 0;
    visible = 1;
}

// ---- Printing text ----

static void scroll(unsigned nr, unsigned top, unsigned left, unsigned bottom,
                   unsigned right, unsigned lines, unsigned attribute, int up)
{
    uint16_t *m = memory(nr);
    uint16_t blank = attribute << 8 | ' ';
    if (right >= COLUMNS) right = COLUMNS - 1;
    if (bottom >= ROWS)   bottom = ROWS - 1;
    if (left > right || top > bottom) return;
    unsigned height = bottom - top + 1, width = right - left + 1;
    if (lines == 0 || lines > height) lines = height;

    if (lines == height && width == COLUMNS && height == ROWS && nr == page()
        && !graphics) {
        dos_colors = attribute == NORMAL;
        clear_console(attribute);
    }

    // The console can move whole lines up by itself. That is much less output
    int fast = up && width == COLUMNS && lines < height && nr == page()
               && !graphics;
    if (fast) {
        update();
        set_color(attribute);
        sequence(top + 1, bottom + 1, 'r');
        sequence(bottom + 1, 1, 'H');
        for (unsigned i = 0; i < lines; i++) add_text("\n");
        sequence(1, ROWS, 'r');
        at = -1;
    }
    for (unsigned i = 0; i < height; i++) {
        unsigned row = up ? top + i : bottom - i;
        uint16_t *to = &m[row * COLUMNS + left];
        if (i + lines < height) {
            memcpy(to, up ? to + lines * COLUMNS : to - lines * COLUMNS,
                   width * 2);
        } else {
            for (unsigned x = 0; x < width; x++) to[x] = blank;
        }
        if (fast) memcpy(&shown[row * COLUMNS], to, COLUMNS * 2);
    }
}

// One character as on a typewriter. attribute = -1: the color stays
static void type(unsigned nr, uint8_t c, int attribute)
{
    uint16_t *m = memory(nr);
    unsigned row = cursor_row(nr), column = cursor_column(nr);
    switch (c) {
        case '\a': return;
        case '\b': if (column > 0) column--;    break;
        case '\r': column = 0;                  break;
        case '\n': row++;                       break;
        default: {
            uint8_t *cell = (uint8_t *)&m[row * COLUMNS + column];
            cell[0] = c;
            if (attribute >= 0) cell[1] = attribute;
            if (++column == COLUMNS) {
                column = 0;
                row++;
            }
        }
    }
    if (row == ROWS) {
        row--;
        scroll(nr, 0, 0, row, COLUMNS - 1, 1,
               m[row * COLUMNS + cursor_column(nr)] >> 8, 1);
    }
    set_cursor(nr, row, column);
}

// Programs may print ANSI sequences via DOS. The console understands them, with
// two differences from ANSI.SYS: ESC[2J also moves the cursor to the top there,
// and the normal color is gray on black
static char     sequence_buf[40];       // may arrive character by character
static unsigned sequence_length = 0;
static char     colors[64];             // set by the program. Our own output
static unsigned colors_length = 0;      // changes them, so remember them
static int      uses_ansi = 0;

static void normal_colors(void)
{
    add_text(dos_colors && full ? "\x1b[0;37;40m" : "\x1b[0m");
}

static void run_sequence(void)
{
    const char *s = sequence_buf;
    unsigned n = sequence_length;
    sequence_length = 0;
    if (s[n - 1] != 'm') {
        add(s, n);
        if (n == 4 && memcmp(s, "\x1b[2J", 4) == 0) add_text("\x1b[H");
        return;
    }
    // Everything after the last 0 counts
    const char *rest = s + 2;
    int reset = n == 3;
    for (const char *p = s + 2; p < &s[n]; ) {
        unsigned length = strspn(p, "0123456789");
        if (length == strspn(p, "0")) {
            reset = 1;
            rest = p + length + (p[length] == ';');
        }
        p += length + 1;
    }
    if (reset) {
        normal_colors();
        colors_length = 0;
    }
    unsigned length = &s[n] - rest;
    if (length <= 1) return;
    add_text("\x1b[");
    add(rest, length);
    if (colors_length + 2 + length > sizeof colors) return;
    memcpy(&colors[colors_length], "\x1b[", 2);
    memcpy(&colors[colors_length + 2], rest, length);
    colors_length += 2 + length;
}

static void put_ansi(char c)
{
    if (sequence_length > 0) {
        if (sequence_length < sizeof sequence_buf - 1)
            sequence_buf[sequence_length++] = c;
        sequence_buf[sequence_length] = 0;
        if (sequence_length == 2 ? c != '[' : c >= '@' && c <= '~')
            run_sequence();
    } else if (c == 0x1B) {
        sequence_buf[sequence_length++] = c;
    } else if (c == '\t') {
        send();
        refresh();
        add("        ", 8 - cursor_column(page()) % 8);
    } else if (c != '\a') {
        add(&c, 1);
    }
}

void write_console(const char *s, unsigned n)
{
    if (!full && changed()) use_full();
    if (memchr(s, 0x1B, n)) uses_ansi = 1;
    if (full && !uses_ansi) {
        for (unsigned i = 0; i < n; i++) {
            if (s[i] != '\t') {
                type(page(), s[i], -1);
                continue;
            }
            do type(page(), ' ', -1);
            while (cursor_column(page()) % 8 != 0);
        }
        return;
    }
    if (full) {
        video_begin();
        normal_colors();
        add(colors, colors_length);
    }
    for (unsigned i = 0; i < n; i++) put_ansi(s[i]);
    send();
    refresh();
}

// ---- int 10h ----

static void set_mode(unsigned mode)
{
    int keep = mode & 0x80;
    mode &= 0x7F;
    write8(BDA, BDA_MODE, mode);
    write8(BDA, BDA_PAGE, 0);
    write16(BDA, BDA_PAGE_START, 0);
    write16(BDA, BDA_SHAPE, 0x0607);
    crtc[0x0A] = 6;
    crtc[0x0B] = 7;
    for (int i = 0; i < 8; i++) set_cursor(i, 0, 0);
    if (mode > 3 && mode != 7) {
        if (!graphics)
            warn(_("The program uses graphics. They are not visible yet"));
        graphics = 1;
        return;
    }
    graphics = 0;
    usual_font();
    if (!keep) {
        for (int i = 0; i < 8 * PAGE_SIZE / 2; i++) memory(0)[i] = BLANK;
        dos_colors = 1;
    }
    use_full();
}

static void show_page(unsigned nr)
{
    write8(BDA, BDA_PAGE, nr & 7);
    write16(BDA, BDA_PAGE_START, (nr & 7) * PAGE_SIZE);
    set_cursor(nr & 7, cursor_row(nr), cursor_column(nr));
}

static void write_string(void)              // function 13h
{
    unsigned nr = BH & 7, count = cpu.r[CX].x, from = cpu.r[BP].x;
    unsigned row = cursor_row(nr), column = cursor_column(nr);
    set_cursor(nr, DH < ROWS ? DH : ROWS - 1, DL < COLUMNS ? DL : COLUMNS - 1);
    while (count-- > 0) {
        uint8_t c = read8(cpu.s[ES], from++);
        type(nr, c, AL & 2 ? read8(cpu.s[ES], from++) : BL);
    }
    if (!(AL & 1)) set_cursor(nr, row, column);
}

void video_interrupt(void)
{
    unsigned nr = BH & 7, cell, count;
    // Here the program asks for its own screen. The other functions are also
    // used by programs that only print text
    if ((AH >= 0x05 && AH <= 0x0A) || AH == 0x02 || AH == 0x13)
        if (!graphics) use_full();

    switch (AH) {
        case 0x00: set_mode(AL);            break;
        case 0x01:                          // shape of the cursor
            write16(BDA, BDA_SHAPE, cpu.r[CX].x);
            crtc[0x0A] = CH;
            crtc[0x0B] = CL;
            break;
        case 0x02:
            set_cursor(nr, DH, DL);         // may be outside to hide it
            break;
        case 0x03:
            DL = read8(BDA, BDA_CURSOR + 2 * nr);
            DH = read8(BDA, BDA_CURSOR + 2 * nr + 1);
            cpu.r[CX].x = read16(BDA, BDA_SHAPE);
            break;
        case 0x05: show_page(AL);           break;
        case 0x06:
        case 0x07:
            scroll(page(), CH, CL, DH, DL, AL, BH, AH == 6);
            break;
        case 0x08:                          // read character
            cpu.r[AX].x = memory(nr)[cursor_row(nr) * COLUMNS + cursor_column(nr)];
            break;
        case 0x09:                          // characters, cursor stays there
        case 0x0A:
            cell  = cursor_row(nr) * COLUMNS + cursor_column(nr);
            count = cpu.r[CX].x;
            for (; count > 0 && cell < ROWS * COLUMNS; count--, cell++) {
                uint8_t *p = (uint8_t *)&memory(nr)[cell];
                p[0] = AL;
                if (AH == 9) p[1] = BL;
            }
            break;
        case 0x0E: {                        // print as on a typewriter
            char c = AL;
            if (full) type(page(), c, -1);
            else      write_console(&c, 1);
            break;
        }
        case 0x0F:                          // which mode?
            AL = read8(BDA, BDA_MODE);
            AH = COLUMNS;
            BH = page();
            break;
        case 0x10:
            if (AL == 0x03) blinking = BL != 0;
            break;
        case 0x11:                          // character set
            character_set();
            break;
        case 0x12:                          // more about the card: a VGA
            if (BL != 0x10) break;
            cpu.r[BX].x = 0x0003;
            cpu.r[CX].x = 0x0009;
            break;
        case 0x13: write_string();          break;
        case 0x1A:
            if (AL == 0) cpu.r[BX].x = 0x0008;
            AL = 0x1A;
            break;
    }
}

// ---- Ports ----

unsigned video_in(unsigned port)
{
    return port == 0x3D4 ? crtc_index : port == 0x3D5 ? crtc[crtc_index] : 0xFF;
}

void video_out(unsigned port, unsigned value)
{
    if (port == 0x3D4) crtc_index = value;
    if (port == 0x3D5) crtc[crtc_index] = value;
    if (port == 0x3C4) sequencer_index = value;
    if (port == 0x3C5 && sequencer_index == 2) {
        // Which parts of the memory can be written? Part 2 = the images
        int open = (value & 0x0F) == 0x04;
        if (font_open && !open) font_changed = 1;
        font_open = open;
    }
    if (port == 0x3D8) blinking = (value & 0x20) != 0;
}

void video_init(void)
{
    write8(BDA, BDA_MODE, 3);
    write16(BDA, BDA_COLUMNS, COLUMNS);
    write16(BDA, BDA_PAGE_SIZE, PAGE_SIZE);
    write16(BDA, BDA_SHAPE, 0x0607);
    write16(BDA, BDA_PORT, 0x3D4);
    write8(BDA, BDA_ROWS, ROWS - 1);
    write16(BDA, BDA_HEIGHT, 16);
    crtc[0x0A] = 6;
    crtc[0x0B] = 7;
    bdos_call(0x108, (uint64_t)usual);
    memcpy(current, usual, sizeof current);
    memcpy(address(FONT_COPY, 0), usual, sizeof usual);
    usual_font();
    for (int i = 0; i < 8 * PAGE_SIZE / 2; i++) memory(0)[i] = BLANK;
    refresh();
}
