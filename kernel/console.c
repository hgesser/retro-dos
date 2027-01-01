// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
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

// We always draw 640 x 480 pixels. If the screen has more, each of them becomes
// a square of scale x scale, in the middle of a black border
#define WIDTH  (COLUMNS * FONT_W)
#define HEIGHT (ROWS * FONT_H)

static struct framebuffer fb;       // address = 0: there is no screen
static uint32_t scale;
static uint32_t left, above;        // width of the border
static int graphics = 0;        // the mode, not 0 = framebuffer belongs to a program

// The same three for the large screen, and its size
static uint32_t large_scale, large_left, large_above;
static struct screen_size large;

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

// Convert a color from 0x00RRGGBB to what belongs into the framebuffer
static uint32_t native(uint32_t c)
{
    if (fb.swapped) c = (c >> 16 & 0xFF) | (c & 0xFF00) | (c & 0xFF) << 16;
    if (fb.bits == 16)
        return (c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F);
    return c | fb.opaque;
}

// Everything on the screen passes through here: draw count pixels of our 640 x
// 480 from (x, y) to the right. The colors are already converted
static void draw_pixels(uint32_t x, uint32_t y, const uint32_t *colors,
                        uint32_t count)
{
    uintptr_t line = fb.address + (above + (uint64_t)y * scale) * fb.pitch
                     + (left + x * scale) * (fb.bits / 8);
    for (uint32_t i = 0; i < scale; i++, line += fb.pitch) {
        if (fb.bits == 16) {
            volatile uint16_t *p = (volatile uint16_t *)line;
            for (uint32_t n = 0; n < count; n++)
                for (uint32_t j = 0; j < scale; j++) *p++ = colors[n];
        } else {
            volatile uint32_t *p = (volatile uint32_t *)line;
            for (uint32_t n = 0; n < count; n++)
                for (uint32_t j = 0; j < scale; j++) *p++ = colors[n];
        }
    }
}

// put one cell of the text buffer on the screen
static void draw_cell(int x, int y)
{
    if (fb.address == 0 || graphics) return;
    struct cell z = screen[y][x];
    const uint8_t *glyph = &glyphs[z.ch * FONT_H];
    uint32_t f = native(palette[z.attr & 0x0F]), b = native(palette[z.attr >> 4]);

    for (int line = 0; line < FONT_H; line++) {
        uint32_t colors[FONT_W];
        for (int bit = 0; bit < FONT_W; bit++)
            colors[bit] = glyph[line] & (0x80 >> bit) ? f : b;
        draw_pixels(x * FONT_W, y * FONT_H + line, colors, FONT_W);
    }
}

static void draw_all(void)
{
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLUMNS; x++) draw_cell(x, y);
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
    // Without a border the whole image can move up. Otherwise the framebuffer is
    // large, and reading from it is slow. Then only draw what is different
    int move = scale == 1 && left == 0 && fb.bits == 32;
    for (int y = top + 1; y <= bottom; y++)
        for (int x = 0; x < COLUMNS; x++) {
            struct cell old = screen[y-1][x], new = screen[y][x];
            screen[y-1][x] = new;
            if (!move && (old.ch != new.ch || old.attr != new.attr))
                draw_cell(x, y - 1);
        }
    if (move && bottom > top && fb.address && !graphics) {
        uintptr_t first = fb.address + (above + top * FONT_H) * fb.pitch;
        copy_up((volatile void *)first, (volatile void *)(first + FONT_H * fb.pitch),
                (bottom - top) * FONT_H * fb.pitch);
    }
    clear_cells(bottom, 0, COLUMNS);
}

void console_cursor(int on)
{
    if (fb.address == 0 || graphics) return;
    draw_cell(col, row);
    if (!on || cursor_hidden) return;

    // Two lines at the bottom of the cell, like on a VGA card, in the text
    // color of the cell. If that would be invisible, the opposite color
    uint8_t attr = screen[row][col].attr;
    uint8_t color = attr & 0x0F;
    if (color == attr >> 4) color ^= 7;
    uint32_t colors[FONT_W];
    for (int bit = 0; bit < FONT_W; bit++) colors[bit] = native(palette[color]);
    for (int line = 13; line < 15; line++)
        draw_pixels(col * FONT_W, row * FONT_H + line, colors, FONT_W);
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
    if (parse(c)) return;

    switch (c) {
        case '\a':                      // there is no bell. Its symbol: console_symbol()
            return;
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
    if (fb.address == 0) return;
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

int console_mode(void)
{
    return graphics;
}

uint32_t console_divisor(uint32_t width, uint32_t height, int mode)
{
    uint32_t n = 1;
    while (width / n > MODE_WIDTH(mode) || height / n > MODE_HEIGHT(mode)) n++;
    return n;
}

static void fill_black(void)
{
    for (uint32_t y = 0; y < fb.height; y++) {
        uintptr_t line = fb.address + (uint64_t)y * fb.pitch;
        for (uint32_t x = 0; x < fb.width; x++)
            if (fb.bits == 16) ((volatile uint16_t *)line)[x] = native(0);
            else               ((volatile uint32_t *)line)[x] = native(0);
    }
}

int console_graphics(int mode)
{
    int before = graphics;
    if (fb.address == 0 || mode == before) return before;
    graphics = mode;
    // The large screen also uses the border
    if (mode > 1 || (before > 1 && (left || above))) fill_black();
    if (mode > 1) {
        large_scale  = console_divisor(fb.width, fb.height, mode);
        large.width  = fb.width / large_scale;
        large.height = fb.height / large_scale;
        large_left   = (fb.width  - large.width  * large_scale) / 2;
        large_above  = (fb.height - large.height * large_scale) / 2;
    } else if (mode) {
        uint32_t black[FONT_W];
        for (int i = 0; i < FONT_W; i++) black[i] = native(0);
        for (int y = 0; y < HEIGHT; y++)
            for (int x = 0; x < WIDTH; x += FONT_W)
                draw_pixels(x, y, black, FONT_W);
    } else {
        draw_all();
    }
    return before;
}

void console_draw(const struct image *image)
{
    const uint32_t screen_width = WIDTH, screen_height = HEIGHT;
    uint32_t sx = image->scale_x, sy = image->scale_y;
    uint32_t w = image->width, h = image->height;

    if (graphics != 1 || sx == 0 || sy == 0) return;
    if (image->x >= screen_width || image->y >= screen_height) return;
    if (w > (screen_width  - image->x) / sx) w = (screen_width  - image->x) / sx;
    if (h > (screen_height - image->y) / sy) h = (screen_height - image->y) / sy;
    if (w == 0) return;

    uint32_t color = native(image->palette[0]);
    uint32_t colors[WIDTH];
    uint8_t  last = 0;
    for (uint32_t y = 0; y < h; y++) {
        uint32_t n = 0;
        uintptr_t src = (uintptr_t)image->pixels + (uint64_t)y * image->stride;

        // Always read 8 pixels at once
        uint64_t eight = *(const uint64_t *)(src & ~7UL) >> (src & 7) * 8;
        for (uint32_t x = 0; x < w; x++, src++, eight >>= 8) {
            if (x > 0 && (src & 7) == 0) eight = *(const uint64_t *)src;
            if ((uint8_t)eight != last) {
                last = (uint8_t)eight;
                color = native(image->palette[last]);
            }
            for (uint32_t i = 0; i < sx; i++) colors[n++] = color;
        }
        for (uint32_t j = 0; j < sy; j++)
            draw_pixels(image->x, image->y + y * sy + j, colors, n);
    }
}

void console_size(struct screen_size *size)
{
    *size = graphics > 1 ? large
          : (struct screen_size){ fb.address ? WIDTH : 0, fb.address ? HEIGHT : 0 };
}

typedef uint32_t __attribute__((may_alias)) word;

// Copy a finished line to the screen, 8 bytes at a time as far as possible
static void copy_line(uintptr_t to, const void *line, uint32_t bytes)
{
    const word *from = line;
    if (to & 4 && bytes >= 4) {
        *(volatile uint32_t *)to = *from++;
        to += 4;
        bytes -= 4;
    }
    for (; bytes >= 8; bytes -= 8, to += 8, from += 2)
        *(volatile uint64_t *)to = from[0] | (uint64_t)from[1] << 32;
    if (bytes >= 4) {
        *(volatile uint32_t *)to = *from++;
        to += 4;
        bytes -= 4;
    }
    if (bytes) *(volatile uint16_t *)to = *from;
}

#define LINE_MAX 8192           // pixels of a monitor side by side

void console_draw_picture(const struct picture *p)
{
    static union {
        uint32_t c32[LINE_MAX];
        uint16_t c16[LINE_MAX];
    } line;
    uint32_t w = p->width, h = p->height, n = large_scale;

    if (graphics <= 1 || p->x >= large.width || p->y >= large.height) return;
    if (w > large.width  - p->x) w = large.width  - p->x;
    if (h > large.height - p->y) h = large.height - p->y;
    if (w == 0 || w * n > LINE_MAX) return;

    uint32_t bytes = fb.bits / 8;
    uintptr_t to = fb.address + (large_above + (uint64_t)p->y * n) * fb.pitch
                   + (large_left + p->x * n) * bytes;
    int simple = fb.bits == 32 && !fb.swapped && n == 1;
    for (uint32_t y = 0; y < h; y++) {
        const uint32_t *from = p->pixels + (uint64_t)y * p->stride;
        if (simple) {
            for (uint32_t x = 0; x < w; x++) line.c32[x] = from[x] | fb.opaque;
        } else {
            uint32_t *l32 = line.c32;
            uint16_t *l16 = line.c16;
            for (uint32_t x = 0; x < w; x++) {
                uint32_t c = native(from[x] & 0xFFFFFF);
                for (uint32_t i = 0; i < n; i++)
                    if (fb.bits == 16) *l16++ = c;
                    else               *l32++ = c;
            }
        }
        // With 16 bits the address may be in the middle of 4 bytes
        for (uint32_t i = 0; i < n; i++, to += fb.pitch) {
            if (to & 2)
                for (uint32_t x = 0; x < w * n; x++)
                    ((volatile uint16_t *)to)[x] = line.c16[x];
            else
                copy_line(to, &line, w * n * bytes);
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

int console_cursor_hidden(void)
{
    return cursor_hidden;
}

int console_column(void)
{
    return wrap ? COLUMNS : col;
}

void console_init(void)
{
    console_set_glyphs(0, 256, 0);
    clear_screen(2);
}

int console_use(const struct framebuffer *new)
{
    if (new->address == 0 || new->width < WIDTH || new->height < HEIGHT
        || (new->bits != 16 && new->bits != 32)
        || new->pitch < new->width * (new->bits / 8)) return 0;

    fb = *new;
    scale = fb.width / WIDTH;
    if (scale > fb.height / HEIGHT) scale = fb.height / HEIGHT;
    left  = (fb.width  - WIDTH  * scale) / 2;
    above = (fb.height - HEIGHT * scale) / 2;
    return 1;
}

int console_attach(const struct framebuffer *new)
{
    if (!console_use(new)) return 0;
    if (left || above) fill_black();
    draw_all();
    return 1;
}
