// keys.c: shows the code of every key, and all colors. Esc ends the program
// Retro-DOS: tcc keys.c        macOS: devel/mac/cc keys.c -o keys

#include <stdio.h>
#include <keyboard.h>
#include <screen.h>

#define LINES 10                        // so many keys fit

int main(void)
{
    char text[SCREEN_WIDTH + 1];
    int ascii;

    for (int y = 0; y < SCREEN_HEIGHT; y++)
        for (int x = 0; x < SCREEN_WIDTH; x++) screen[y][x] = 0x07 << 8 | ' ';
    for (int color = 0; color < 256; color++) {     // background * 16 + foreground
        snprintf(text, sizeof text, " %02X ", color);
        screen_text(8 + color % 16 * 4, 2 + color / 16, color, text);
    }
    screen_text(8, 0, 0x1F, " Colors, and below the codes of the keys. Esc: end ");
    screen_cursor(0, 0, 0);

    do {
        screen_update();                // only now everything becomes visible
        unsigned key = key_read();
        ascii = key & 0xFF;
        snprintf(text, sizeof text, "scan code 0x%02X   ASCII 0x%02X   %c", key >> 8, ascii,
                 ascii >= ' ' ? ascii : ' ');
        screen_scroll(19, 19 + LINES - 1, 0x07);
        screen_text(8, 19 + LINES - 1, 0x0E, text);
    } while (ascii != 27);

    screen_close();
    return 0;
}
