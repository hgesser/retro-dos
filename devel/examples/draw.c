// draw.c: graphics with 640 x 480 pixels and the mouse, only for Retro-DOS
// tcc draw.c

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <keyboard.h>
#include <video.h>

#define WIDTH  640
#define HEIGHT 480
#define BAR    24                       // height of the bar with the colors
#define COLORS 8
#define INVERT 8                        // so many numbers further is the opposite color

static uint8_t pixels[HEIGHT][WIDTH];   // one byte per pixel, the number of its color

static const uint32_t palette[256] = {  // 0xRRGGBB
    0x101020, 0xFFFFFF, 0xFF4040, 0xFFA020, 0xFFF040, 0x40D040, 0x40A0FF, 0xC060FF,
    0xFFFFFF, 0x000000, 0x00FFFF, 0x0060E0, 0x0010C0, 0xC030C0, 0xC06000, 0x40A000,
};

static int mouse_x = WIDTH / 2, mouse_y = HEIGHT / 2;

static void dot(int x, int y, int radius, int color)
{
    for (int dy = -radius; dy <= radius; dy++)
        for (int dx = -radius; dx <= radius; dx++) {
            int px = x + dx, py = y + dy;
            if (dx * dx + dy * dy > radius * radius) continue;
            if (px >= 0 && px < WIDTH && py >= BAR && py < HEIGHT) pixels[py][px] = color;
        }
}

static void line(int x1, int y1, int x2, int y2, int color)
{
    int steps = abs(x2 - x1) > abs(y2 - y1) ? abs(x2 - x1) : abs(y2 - y1);
    for (int i = 0; i <= steps; i++)
        dot(steps ? x1 + (x2 - x1) * i / steps : x1,
            steps ? y1 + (y2 - y1) * i / steps : y1, 2, color);
}

// A cross in the opposite colors. The second time it disappears again
static void pointer(void)
{
    for (int i = -6; i <= 6; i++) {
        if (mouse_x + i >= 0 && mouse_x + i < WIDTH) pixels[mouse_y][mouse_x + i] ^= INVERT;
        if (i && mouse_y + i >= 0 && mouse_y + i < HEIGHT)
            pixels[mouse_y + i][mouse_x] ^= INVERT;
    }
}

static void clear(int color)
{
    for (int y = 0; y < HEIGHT; y++)
        for (int x = 0; x < WIDTH; x++) {
            int c = x * COLORS / WIDTH;
            if (y >= BAR)                        pixels[y][x] = 0;
            else if (c == color && y >= BAR - 4) pixels[y][x] = 1;      // the one in use
            else                                 pixels[y][x] = c;
        }
}

static void mark(int color)
{
    for (int y = BAR - 4; y < BAR; y++)
        for (int x = 0; x < WIDTH; x++)
            pixels[y][x] = x * COLORS / WIDTH == color ? 1 : x * COLORS / WIDTH;
}

static void show(void)
{
    struct image image = { .pixels = pixels[0], .palette = palette, .stride = WIDTH,
                           .width = WIDTH, .height = HEIGHT, .scale_x = 1, .scale_y = 1 };
    pointer();
    video_draw(&image);
    pointer();
}

static int limit(int n, int max) { return n < 0 ? 0 : n > max ? max : n; }

int main(void)
{
    struct mouse_event event;
    int color = 3;

    if (mouse_read(0) < 0) {
        puts("There is no mouse");
        return 1;
    }
    puts("Left button: draw, or choose a color at the top. Right button: erase");
    puts("c: clear, Esc: end");
    puts("Press a key to start");
    key_read();

    video_graphics(1);
    clear(color);
    show();
    for (;;) {
        int changed = 0;
        while (mouse_read(&event) > 0) {
            int x = limit(mouse_x + event.x, WIDTH - 1);
            int y = limit(mouse_y + event.y, HEIGHT - 1);
            if ((event.buttons & MOUSE_LEFT) && y < BAR) mark(color = x * COLORS / WIDTH);
            else if (event.buttons & MOUSE_LEFT)  line(mouse_x, mouse_y, x, y, color);
            else if (event.buttons & MOUSE_RIGHT) line(mouse_x, mouse_y, x, y, 0);
            mouse_x = x;
            mouse_y = y;
            changed = 1;
        }
        if (changed) show();
        if (key_ready()) {
            int key = key_read() & 0xFF;
            if (key == 27 || key == 3) break;
            if (key == 'c') {
                clear(color);
                show();
            }
        }
        usleep(5000);
    }
    video_graphics(0);
    return 0;
}
