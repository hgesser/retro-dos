// Retro-DOS
// console.c: text screen with ANSI colors

#include "console.h"
#include "cp437.h"
#include "symbol.h"

#define COLUMNS 80
#define ROWS    30
#define FONT_W  8
#define FONT_H  GLYPH_SIZE

static const uint8_t font[256 * FONT_H] = {
#embed "fonts/spleen-8x16-cp437.raw"
};

// The images in use, programs may change them. For those they have changed,
// there is a similar character for the serial port
static uint8_t  glyphs[256 * FONT_H];
static uint16_t similar[256];       // 0 = the usual one

static volatile uint32_t *fb;
static uint32_t fb_stride;      // pixels per line
static int graphics = 0;        // framebuffer belongs to a program

// Text buffer: the authoritative screen content, the framebuffer is only an
// image of it. Same layout as on the PC (B800:0000).
struct cell {
    uint8_t ch;
    uint8_t attr;       // bits 0–3: foreground, 4–7: background
};
static struct cell screen[ROWS][COLUMNS];

// the 16 classic VGA colors, 0x00RRGGBB
static const uint32_t palette[16] = {
    0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
    0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
    0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
    0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF,
};

// ANSI numbers the colors differently from the PC: 1 is red, not blue
static const uint8_t from_ansi[8] = { 0, 4, 2, 6, 1, 5, 3, 7 };

#define NORMAL_FG 15            // white on dark blue
#define NORMAL_BG 1

static int col = 0, row = 0;
static int wrap = 0;            // last column written, the next
                                // character goes to the next line
static int saved_col = 0, saved_row = 0;
static int cursor_hidden = 0;
static int top = 0, bottom = ROWS - 1; // only these lines scroll, ESC[1;24r

static uint8_t fg = NORMAL_FG, bg = NORMAL_BG;
static int bold = 0, bright_bg = 0, reverse = 0;

static uint8_t attribute(void)
{
    uint8_t f = bold ? fg | 8 : fg;
    uint8_t b = bright_bg ? bg | 8 : bg;
    return reverse ? f << 4 | b : b << 4 | f;
}

// ---- Drawing ----

// put one cell of the text buffer on the screen
static void draw_cell(int x, int y)
{
    if (graphics) return;
    struct cell z = screen[y][x];
    const uint8_t *glyph = &glyphs[z.ch * FONT_H];
    uint32_t f = palette[z.attr & 0x0F], b = palette[z.attr >> 4];
    volatile uint32_t *p = fb + y * FONT_H * fb_stride + x * FONT_W;

    for (int line = 0; line < FONT_H; line++, p += fb_stride)
        for (int bit = 0; bit < FONT_W; bit++)
            p[bit] = glyph[line] & (0x80 >> bit) ? f : b;
}

// clear the cells from x1 up to but not including x2 in the current color
static void clear_cells(int y, int x1, int x2)
{
    for (int x = x1; x < x2; x++) {
        screen[y][x].ch   = ' ';
        screen[y][x].attr = attribute();
        draw_cell(x, y);
    }
}

static void copy_up(volatile void *dst, volatile void *src, uint64_t bytes)
{
    asm volatile(
        "1: ldp  x3, x4, [%1], #16  \n"   // read 16 bytes, src += 16
        "   stp  x3, x4, [%0], #16  \n"   // write 16 bytes, dst += 16
        "   subs %2, %2, #16        \n"
        "   b.ne 1b                 \n"
        : "+r"(dst), "+r"(src), "+r"(bytes)
        :
        : "x3", "x4", "cc", "memory");
}

// one line down, at the bottom everything moves up
static void line_feed(void)
{
    if (row != bottom) {
        if (row < ROWS - 1) row++;
        return;
    }
    for (int y = top + 1; y <= bottom; y++)
        for (int x = 0; x < COLUMNS; x++)
            screen[y-1][x] = screen[y][x];
    volatile uint32_t *first = fb + top * FONT_H * fb_stride;
    if (bottom > top && !graphics)
        copy_up(first, first + FONT_H * fb_stride,
                (bottom - top) * FONT_H * fb_stride * 4);
    clear_cells(bottom, 0, COLUMNS);
}

void console_cursor(int on)
{
    if (fb == 0 || graphics) return;
    draw_cell(col, row);
    if (!on || cursor_hidden) return;

    // Two lines at the bottom of the cell, like on a VGA card, in the text
    // color of the cell. If that would be invisible, the opposite color
    uint8_t attr = screen[row][col].attr;
    uint8_t color = attr & 0x0F;
    if (color == attr >> 4) color ^= 7;
    volatile uint32_t *p = fb + (row * FONT_H + 13) * fb_stride + col * FONT_W;
    for (int line = 0; line < 2; line++, p += fb_stride)
        for (int bit = 0; bit < FONT_W; bit++)
            p[bit] = palette[color];
}

// ---- ANSI sequences ----

#define MAX_PARAMS 16

static enum { TEXT, ESCAPE, SEQUENCE } state = TEXT;
static int  params[MAX_PARAMS];     // -1 = not given
static int  param_count;
static char private;                // '?' in ESC[?25h

static int clamp(int v, int max)    // limit to 0 to max
{
    return v < 0 ? 0 : v > max ? max : v;
}

static void set_color(int p)
{
    if      (p <= 0)  {
        fg = NORMAL_FG;
        bg = NORMAL_BG;
        bold = bright_bg = reverse = 0;
    }
    else if (p == 1)                bold = 1;
    else if (p == 5)                bright_bg = 1;  // PC: blinking or bright
    else if (p == 7)                reverse = 1;
    else if (p == 22)               bold = 0;
    else if (p == 25)               bright_bg = 0;
    else if (p == 27)               reverse = 0;
    else if (p >= 30 && p <= 37)    fg = from_ansi[p - 30];
    else if (p == 39)               fg = NORMAL_FG;
    else if (p >= 40 && p <= 47)    bg = from_ansi[p - 40];
    else if (p == 49)               bg = NORMAL_BG;
    else if (p >= 90 && p <= 97)    fg = from_ansi[p - 90] | 8;
    else if (p >= 100 && p <= 107)  bg = from_ansi[p - 100] | 8;
}

static void clear_line(int what)
{
    if (what == 0) clear_cells(row, col, COLUMNS);
    if (what == 1) clear_cells(row, 0, col + 1);
    if (what == 2) clear_cells(row, 0, COLUMNS);
}

static void clear_screen(int what)
{
    if (what > 2) return;
    if (what < 2) clear_line(what);
    int first = what == 0 ? row + 1 : 0;
    int last  = what == 1 ? row : ROWS;
    for (int y = first; y < last; y++)
        clear_cells(y, 0, COLUMNS);
}

// The sequence is complete, c is the letter at the end
static void run_sequence(char c)
{
    int p = params[0];
    int n = p > 0 ? p : 1;              // count, 1 if not given

    if (private) {
        if (p == 25 && c == 'l') cursor_hidden = 1;
        if (p == 25 && c == 'h') cursor_hidden = 0;
        return;
    }
    if (c != 'm') wrap = 0;
    switch (c) {
        case 'm':
            for (int i = 0; i < param_count; i++)
                set_color(params[i]);
            break;
        case 'H':
        case 'f':
            row = clamp(n - 1, ROWS - 1);
            col = clamp((param_count > 1 ? params[1] : 1) - 1, COLUMNS - 1);
            break;
        case 'A': row = clamp(row - n, ROWS - 1);       break;
        case 'B': row = clamp(row + n, ROWS - 1);       break;
        case 'C': col = clamp(col + n, COLUMNS - 1);    break;
        case 'D': col = clamp(col - n, COLUMNS - 1);    break;
        case 'J': clear_screen(p < 0 ? 0 : p);          break;
        case 'K': clear_line(p < 0 ? 0 : p);            break;
        case 'r':                       // scroll region, everything if not
                                        // given
            top    = clamp(n - 1, ROWS - 1);
            bottom = param_count > 1 && params[1] > 0
                     ? clamp(params[1] - 1, ROWS - 1) : ROWS - 1;
            if (top >= bottom) {
                top = 0;
                bottom = ROWS - 1;
            }
            row = col = 0;
            break;
        case 's': saved_col = col; saved_row = row;     break;
        case 'u': col = saved_col; row = saved_row;     break;
    }
}

// Character inside a sequence, 1 = it belonged to it
static int parse(char c)
{
    if (c == 0x1B) {
        state = ESCAPE;
        return 1;
    }
    if (state == TEXT) return 0;
    if (state == ESCAPE) {
        if (c != '[') {                 // unknown to us
            state = TEXT;
            return 0;
        }
        state = SEQUENCE;
        params[0] = -1;
        param_count = 1;
        private = 0;
        return 1;
    }

    int *p = &params[param_count - 1];
    if (c >= '0' && c <= '9') {
        if (*p < 0) *p = 0;
        if (*p < 10000) *p = *p * 10 + c - '0';
    } else if (c == ';') {
        if (param_count < MAX_PARAMS) param_count++;
        params[param_count - 1] = -1;
    } else if (c == '?') {
        private = c;
    } else if (c >= '@' && c <= '~') {
        state = TEXT;
        run_sequence(c);
    } else if ((uint8_t)c < 0x20) {     // broken sequence: still execute \n
        state = TEXT;
        return 0;
    }
    return 1;
}

// ---- Output ----

void console_put(char c)
{
    if (fb == 0) return;
    if (parse(c)) return;

    switch (c) {
        case '\r':
            col = 0;
            wrap = 0;
            return;
        case '\n':
            wrap = 0;
            line_feed();
            return;
        case '\b':
            wrap = 0;
            if (col > 0) col--;
            return;
    }
    console_symbol(c);
}

void console_symbol(uint8_t c)
{
    if (fb == 0) return;
    if (wrap) {
        wrap = 0;
        col = 0;
        line_feed();
    }
    screen[row][col].ch   = c;
    screen[row][col].attr = attribute();
    draw_cell(col, row);
    if (col < COLUMNS - 1) col++;
    else                   wrap = 1;
}

// ---- Images of the characters ----

void console_set_glyphs(unsigned first, unsigned count, const uint8_t *new)
{
    uint8_t changed[256] = { 0 };
    if (first > 255) return;
    if (count > 256 - first) count = 256 - first;
    if (new == 0) new = &font[first * FONT_H];

    for (unsigned c = first; c < first + count; c++, new += FONT_H) {
        uint8_t *old = &glyphs[c * FONT_H];
        int usual = 1;
        for (int i = 0; i < FONT_H; i++) {
            if (old[i] != new[i]) changed[c] = 1;
            if (new[i] != font[c * FONT_H + i]) usual = 0;
            old[i] = new[i];
        }
        if (changed[c]) similar[c] = usual ? 0 : symbol_similar(c, old, font);
    }
    if (fb == 0) return;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLUMNS; x++)
            if (changed[screen[y][x].ch]) draw_cell(x, y);
}

void console_get_glyphs(uint8_t *copy)
{
    for (int i = 0; i < 256 * FONT_H; i++) copy[i] = glyphs[i];
}

uint32_t console_unicode(uint8_t c)
{
    return similar[c] ? similar[c] : cp437_glyph(c);
}

// ---- Graphics ----

int console_graphics(int on)
{
    int before = graphics;
    if (fb == 0 || on == before) return before;
    graphics = on;
    if (on) {
        for (int y = 0; y < ROWS * FONT_H; y++)
            for (int x = 0; x < COLUMNS * FONT_W; x++)
                fb[y * fb_stride + x] = 0;
    } else {
        for (int y = 0; y < ROWS; y++)
            for (int x = 0; x < COLUMNS; x++)
                draw_cell(x, y);
    }
    return before;
}

void console_draw(const struct image *image)
{
    const uint32_t screen_width = COLUMNS * FONT_W, screen_height = ROWS * FONT_H;
    uint32_t sx = image->scale_x, sy = image->scale_y;
    uint32_t w = image->width, h = image->height;

    if (!graphics || sx == 0 || sy == 0) return;
    if (image->x >= screen_width || image->y >= screen_height) return;
    if (w > (screen_width  - image->x) / sx) w = (screen_width  - image->x) / sx;
    if (h > (screen_height - image->y) / sy) h = (screen_height - image->y) / sy;
    if (w == 0) return;

    uint32_t color = image->palette[0];
    uint8_t  last = 0;
    for (uint32_t y = 0; y < h; y++) {
        volatile uint32_t *p = fb + (image->y + y * sy) * fb_stride + image->x;
        uintptr_t src = (uintptr_t)image->pixels + (uint64_t)y * image->stride;

        // Always read 8 pixels at once
        uint64_t eight = *(const uint64_t *)(src & ~7UL) >> (src & 7) * 8;
        for (uint32_t x = 0; x < w; x++, src++, eight >>= 8) {
            if (x > 0 && (src & 7) == 0) eight = *(const uint64_t *)src;
            if ((uint8_t)eight != last) {
                last = (uint8_t)eight;
                color = image->palette[last];
            }
            for (uint32_t i = 0; i < sx; i++, p++)
                for (uint32_t j = 0; j < sy; j++)
                    p[j * fb_stride] = color;
        }
    }
}

int console_read(uint16_t *cells)
{
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLUMNS; x++)
            *cells++ = screen[y][x].attr << 8 | screen[y][x].ch;
    return row << 8 | col;
}

int console_column(void)
{
    return wrap ? COLUMNS : col;
}

void console_init(volatile uint32_t *framebuffer, uint32_t stride)
{
    fb = framebuffer;
    fb_stride = stride;
    console_set_glyphs(0, 256, 0);
    clear_screen(2);
}
