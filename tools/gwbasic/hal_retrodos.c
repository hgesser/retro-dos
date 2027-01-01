// Retro-DOS
// hal_retrodos.c: screen and keyboard for GW-BASIC 2026

#include <keyboard.h>
#include <screen.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <video.h>
#include "bdos.h"
#include "graphics.h"
#include "hal.h"
#include "tui.h"

static hal_ops_t ops;

// ---- Without the BASIC screen: output to a file ----

static int row = 0, col = 0;

static void put_char(int c)
{
    putchar(c);
    if (c == '\n') {
        if (row < ops.screen_height - 1) row++;
        col = 0;
    } else if (c == '\r') {
        col = 0;
    } else if (c == '\b') {
        if (col > 0) col--;
    } else if (++col == ops.screen_width) {
        col = 0;
        if (row < ops.screen_height - 1) row++;
    }
}

static void put_string(const char *s)
{
    while (*s) put_char((unsigned char)*s++);
}

static int get_row(void) { return row; }
static int get_col(void) { return col; }

// Used for colors, which do not belong in a file
static void write_raw(const char *data, int len)
{
    if (isatty(fileno(stdout))) fwrite(data, 1, len, stdout);
}

// ---- The screen. tui.c manages it and calls render_run ----

static bool changed = false;        // not on the screen yet
static int  scrolled = 0;           // so many lines since then
static int  cursor_x = 0, cursor_y = 0;
static bool cursor_on = true;

static void show(void)
{
    if (!ops.is_tty) return;
    if (tui_flush()) {              // the cursor is behind the new text
        cursor_y = tui.cursor_row;
        cursor_x = tui.cursor_col;
        screen_cursor(cursor_x, cursor_y, cursor_on);
    }
    scrolled = 0;
    if (changed) screen_update();
    changed = false;
    gfx_flush();
}

static void render_run(int y, int x, const uint8_t *chars,
                       const uint8_t *colors, int len)
{
    if (y >= SCREEN_HEIGHT) return;
    if (gfx_active())
        for (int i = 0; i < len; i++)
            gfx_text_update(y, x + i, chars[i], colors[i]);
    for (int i = 0; i < len && x + i < SCREEN_WIDTH; i++)
        screen[y][x + i] = colors[i] << 8 | (chars[i] ? chars[i] : ' ');
    changed = true;
}

static void scroll(int bottom, int color)
{
    // A single statement can print many lines. Show them before they are gone
    if (++scrolled > bottom / 2) show();
    screen_scroll(0, bottom, color);
    gfx_text_scroll(bottom);
    changed = true;
}

static void locate(int y, int x)
{
    cursor_y = y - 1;
    cursor_x = x - 1;
    screen_cursor(cursor_x, cursor_y, cursor_on);
    changed = true;
    show();
}

static void set_cursor_shape(int shape)
{
    cursor_on = shape != 0;
    locate(cursor_y + 1, cursor_x + 1);
}

static void clear(void)
{
    for (int y = 0; y < SCREEN_HEIGHT; y++)
        for (int x = 0; x < SCREEN_WIDTH; x++)
            screen[y][x] = 0x0720;
    changed = true;
}

// ---- Graphics ----

// With SCREEN 1 and 2 the image has 640 x 400 pixels, like the 25 lines of
// text. Text output continues, but can only be seen on the serial port then
void hal_retrodos_graphics(bool on)
{
    if (ops.is_tty) video_graphics(on);
}

void hal_retrodos_draw(const uint8_t *pixels, int stride, int x, int y,
                       int width, int height, const uint32_t *palette)
{
    if (!ops.is_tty) return;
    int scale = stride == 320 ? 2 : 1;
    struct image image = {
        .pixels = pixels + y * stride + x, .palette = palette,
        .stride = stride, .x = x * scale, .y = y * 2,
        .width = width, .height = height, .scale_x = scale, .scale_y = 2,
    };
    video_draw(&image);
}

// ---- Keyboard ----

// Ctrl-C while the output goes to a file. After INKEY$ the BDOS leaves this to us
static void quit(void)
{
    fflush(NULL);
    fputs("^C\n", stderr);
    exit(EXIT_BREAK);
}

static int get_key(void)
{
    if (!isatty(fileno(stdin))) return getchar();
    show();
    if (gfx_active() && cursor_on && !key_ready()) {
        gfx_text_cursor(cursor_y, cursor_x);
        gfx_flush();
        while (!key_ready())
            ;
        gfx_text_cursor(cursor_y, cursor_x);
        gfx_flush();
    }
    unsigned key = key_read();
    if (!ops.is_tty && (key & 0xFF) == CTRL_C) quit();
    return key & 0xFF ? key & 0xFF : 0x100 | key >> 8;
}

static bool key_waiting(void)
{
    if (!isatty(fileno(stdin))) {       // nothing more comes at the end of the
                                        // file
        int c = getchar();
        ungetc(c, stdin);
        return c != EOF;
    }
    show();
    return key_ready();
}

// BASIC asks before every statement. Every eighth time is enough
static bool check_break(void)
{
    static unsigned count = 0;
    if (++count % 8 != 0) return false;
    if (!ops.is_tty) {              // there is no BASIC one could return to. Usually
                                    // the BDOS ends the program here, see quit()
        if (count % 256 == 0 && bdos_call(0x33, BREAK_QUERY)) quit();
        return false;
    }
    show();
    return key_break();
}

// ---- Other programs ----

int hal_retrodos_shell(const char *cmd, bool pause)
{
    fflush(NULL);
    if (!ops.is_tty) return system(cmd);
    bool graphics = gfx_active();
    if (graphics) video_graphics(0);
    screen_close();                 // afterwards screen_update redraws
                                    // everything
    int code = system(cmd);
    if (pause) {
        printf("\nWeiter mit beliebiger Taste . . . ");
        fflush(stdout);
        key_read();
    }
    if (graphics) {
        video_graphics(1);
        gfx_redraw();
    }
    changed = true;
    show();
    return code;
}

// ---- Start and end ----

static void init(void)
{
    ops.is_tty = isatty(fileno(stdin)) && isatty(fileno(stdout));
}

static void finish(void)
{
    screen_close();                 // SYSTEM gets here without tui_leave
    fflush(NULL);
}

static void set_width(int columns) { (void)columns; }
static void nothing(void) {}

static hal_ops_t ops = {
    .putch = put_char,
    .puts = put_string,
    .getch = get_key,
    .kbhit = key_waiting,
    .locate = locate,
    .get_cursor_row = get_row,
    .get_cursor_col = get_col,
    .cls = clear,
    .set_width = set_width,
    .enable_raw = nothing,
    .disable_raw = nothing,
    .write_raw = write_raw,
    .tui_enter = clear,
    .tui_leave = screen_close,
    .render_run = render_run,
    .set_cursor_shape = set_cursor_shape,
    .screen_width = SCREEN_WIDTH,
    .screen_height = SCREEN_HEIGHT,
    .init = init,
    .shutdown = finish,
    .check_break = check_break,
    .scroll = scroll,
};

hal_ops_t *hal_dos_create(void)
{
    return &ops;
}
