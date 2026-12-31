// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// paint.c: draw with the mouse on the large screen

#include <keyboard.h>
#include <libintl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <video.h>

#define BAR       40                    // height of the bar with the colors
#define GRADIENT  384                   // width of the part with all colors
#define MAX_BRUSH 40
#define WHITE     0xFFFFFF

static struct screen_size size;
static uint32_t *image;                 // everything except the pointer
static int mx, my;                      // the pointer
static int brush = 3;                   // radius
static uint32_t color = 0x000000;

static const uint32_t colors[] = {
    0x000000, 0x808080, 0xFFFFFF, 0xC00000, 0xFF8000, 0xFFE000,
    0x00A000, 0x00C0C0, 0x0050FF, 0x8000C0, 0xFF60B0, 0x804000,
};
#define COLORS ((int)(sizeof colors / sizeof *colors))

// The pointer: # = black, . = white
static const char *const pointer[] = {
    "#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#......#", "#.......#",
    "#........#", "#.....#####", "#..#..#", "#.# #..#", "##  #..#", "#    #..#",
    "     #..#", "      ##",
};
#define POINTER_W 11
#define POINTER_H ((int)(sizeof pointer / sizeof *pointer))

static int min(int a, int b) { return a < b ? a : b; }
static int max(int a, int b) { return a > b ? a : b; }

// Bring a part of the image to the screen, together with the pointer
static void show(int x1, int y1, int x2, int y2)
{
    static uint32_t part[POINTER_H][POINTER_W];
    const int w = size.width, h = size.height;
    x1 = max(x1, 0);  y1 = max(y1, 0);
    x2 = min(x2, w);  y2 = min(y2, h);
    if (x1 >= x2 || y1 >= y2) return;
    struct picture p = { image + (size_t)y1 * w + x1, w, x1, y1, x2 - x1, y2 - y1 };
    video_picture(&p);

    if (mx >= x2 || my >= y2 || mx + POINTER_W <= x1 || my + POINTER_H <= y1) return;
    int pw = min(POINTER_W, w - mx), ph = min(POINTER_H, h - my);
    for (int y = 0; y < ph; y++) {
        memcpy(part[y], image + (size_t)(my + y) * w + mx, pw * sizeof(uint32_t));
        for (int x = 0; x < pw && pointer[y][x]; x++)
            if (pointer[y][x] != ' ') part[y][x] = pointer[y][x] == '#' ? 0 : WHITE;
    }
    p = (struct picture){ part[0], POINTER_W, mx, my, pw, ph };
    video_picture(&p);
}

static void fill(int x1, int y1, int x2, int y2, uint32_t c)
{
    for (int y = max(y1, 0); y < min(y2, size.height); y++)
        for (int x = max(x1, 0); x < min(x2, size.width); x++)
            image[(size_t)y * size.width + x] = c;
}

// ---- The bar ----

// All colors of the rainbow, at the top light and at the bottom dark
static uint32_t gradient(int x, int y)
{
    int part = x * 6 / GRADIENT, up = x * 6 % GRADIENT * 255 / GRADIENT;
    int c[3] = { 0, 0, 0 };             // red, green, blue
    c[(part + 1) / 2 % 3] = 255;
    c[part % 2 ? part / 2 : (part / 2 + 1) % 3] = part % 2 ? 255 - up : up;
    int light = y * 510 / (BAR - 1);    // 0 = white, 255 = pure, 510 = black
    for (int i = 0; i < 3; i++)
        c[i] = light <= 255 ? 255 - (255 - c[i]) * light / 255
                            : c[i] * (510 - light) / 255;
    return c[0] << 16 | c[1] << 8 | c[2];
}

static void dot(int cx, int cy, int radius, uint32_t c, int top)
{
    for (int y = max(cy - radius, top); y <= min(cy + radius, size.height - 1); y++)
        for (int x = max(cx - radius, 0); x <= min(cx + radius, size.width - 1); x++)
            if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= radius * radius + radius)
                image[(size_t)y * size.width + x] = c;
}

static void draw_bar(void)
{
    fill(0, 0, size.width, BAR, 0xC0C0C0);
    for (int i = 0; i < COLORS; i++)
        fill(i * BAR + 2, 2, (i + 1) * BAR - 2, BAR - 2, colors[i]);
    for (int y = 0; y < BAR; y++)
        for (int x = 0; x < GRADIENT && COLORS * BAR + x < (int)size.width; x++)
            image[(size_t)y * size.width + COLORS * BAR + x] = gradient(x, y);
    // On the right the brush as it is now
    fill(size.width - BAR, 0, size.width, BAR, color == 0xC0C0C0 ? WHITE : 0xC0C0C0);
    dot(size.width - BAR / 2, BAR / 2, min(brush, BAR / 2 - 1), color, 0);
    show(0, 0, size.width, BAR);
}

static void set_brush(int radius)
{
    brush = max(0, min(radius, MAX_BRUSH));
    draw_bar();
}

// ---- Drawing ----

static void line(int x1, int y1, int x2, int y2, uint32_t c)
{
    int steps = max(abs(x2 - x1), abs(y2 - y1));
    for (int i = 0; i <= steps; i++)
        dot(steps ? x1 + (x2 - x1) * i / steps : x1,
            steps ? y1 + (y2 - y1) * i / steps : y1, brush, c, BAR);
    show(min(x1, x2) - brush, max(min(y1, y2) - brush, BAR),
         max(x1, x2) + brush + 1, max(y1, y2) + brush + 1);
}

static void clear(void)
{
    fill(0, BAR, size.width, size.height, WHITE);
    show(0, BAR, size.width, size.height);
}

static void handle(const struct mouse_event *e)
{
    static uint32_t before = 0;
    static int in_bar = 0;              // the button was pressed there
    int x = mx, y = my;
    mx = max(0, min(mx + e->x, size.width - 1));
    my = max(0, min(my + e->y, size.height - 1));
    if (mx != x || my != y) {
        show(x, y, x + POINTER_W, y + POINTER_H);
        show(mx, my, mx + POINTER_W, my + POINTER_H);
    }
    if (e->wheel) set_brush(brush + e->wheel);

    // The movement up to the click still belongs to the buttons before
    uint32_t held = before & e->buttons, pressed = e->buttons & ~before;
    before = e->buttons;
    if (pressed) in_bar = my < BAR;
    if (in_bar) {
        if (e->buttons & MOUSE_LEFT) {
            color = image[(size_t)min(my, BAR - 1) * size.width + mx];
            draw_bar();
        }
        return;
    }
    if (pressed) {
        x = mx;
        y = my;
    } else if (!held) {
        return;
    }
    if (e->buttons & (MOUSE_LEFT | MOUSE_RIGHT))
        line(x, y, mx, my, e->buttons & MOUSE_LEFT ? color : WHITE);
}

int main(int argc, char **argv)
{
    char *end = "";
    if (argc > 1) size.width = strtoul(argv[1], &end, 10);
    if (argc > 1 && *end == 'x') size.height = strtoul(end + 1, &end, 10);
    if (argc > 2 || *end || (argc > 1 && (!size.width || !size.height))) {
        printf(_("Draw with the mouse.\n\n"
                 "paint [WIDTHxHEIGHT]    at most so many pixels, for example 1024x768\n\n"
                 "Left button: draw or choose a color, right button: erase,\n"
                 "wheel or + and -: size of the brush, C: clear, Esc: quit\n"));
        return argc > 1 && strcmp(argv[1], "/?") != 0;
    }
    if (mouse_read(0) < 0) printf(_("No mouse found, you can still plug one in.\n"));
    if (video_large(&size) != 0) {
        printf(_("There is no screen.\n"));
        return 1;
    }
    image = malloc((size_t)size.width * size.height * sizeof *image);
    if (!image) {
        video_graphics(0);
        printf(_("Not enough memory.\n"));
        return 1;
    }
    mx = size.width / 2;
    my = size.height / 2;
    clear();
    draw_bar();

    for (;;) {
        struct mouse_event e;
        while (mouse_read(&e) == 1) handle(&e);
        if (!key_ready()) continue;
        int key = key_read() & 0xFF;
        if (key == 0x1B)              break;
        if (key == 'c' || key == 'C') clear();
        if (key == '+')               set_brush(brush + 1);
        if (key == '-')               set_brush(brush - 1);
    }
    video_graphics(0);
    printf(_("The screen had %u x %u pixels.\n"), (unsigned)size.width,
           (unsigned)size.height);
    return 0;
}
