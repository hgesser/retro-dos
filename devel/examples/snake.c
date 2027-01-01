// snake.c: a game with colors and keys. The same source works on Retro-DOS and on the Mac
// Retro-DOS: tcc snake.c        macOS: devel/mac/cc snake.c -o snake

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <keyboard.h>
#include <screen.h>

// Every place of the field is two characters wide, so that it looks like a square
#define WIDTH  38
#define HEIGHT 26
#define LEFT   2
#define TOP    2
#define PLACES (WIDTH * HEIGHT)

// Colors: background * 16 + foreground
#define NORMAL 0x07
#define FRAME  0x1F
#define SNAKE  0x2A
#define HEAD   0xEA
#define FOOD   0x4C

// Scan codes of the arrow keys
#define UP     0x48
#define DOWN   0x50
#define LEFTW  0x4B
#define RIGHTW 0x4D
#define ESC    27

struct place { int x, y; };

static struct place snake[PLACES];      // the head is number 0
static int length;
static struct place food;
static int points, best;

static void draw(struct place p, int color)
{
    screen_text(LEFT + 2 * p.x, TOP + p.y, color, "  ");
}

static void draw_field(void)
{
    for (int y = 0; y < SCREEN_HEIGHT; y++)
        for (int x = 0; x < SCREEN_WIDTH; x++)
            screen[y][x] = NORMAL << 8 | ' ';
    for (int x = LEFT - 2; x < LEFT + 2 * WIDTH + 2; x++) {
        screen_text(x, TOP - 1, FRAME, " ");
        screen_text(x, TOP + HEIGHT, FRAME, " ");
    }
    for (int y = TOP; y < TOP + HEIGHT; y++) {
        screen_text(LEFT - 2, y, FRAME, "  ");
        screen_text(LEFT + 2 * WIDTH, y, FRAME, "  ");
    }
    screen_text(2, TOP + HEIGHT + 1, NORMAL, "Arrows: direction   Space: pause   Esc: end");
}

static void show_points(void)
{
    char text[60];
    snprintf(text, sizeof text, "SNAKE   Points: %d   Best: %d   ", points, best);
    screen_text(2, 0, 0x0E, text);
}

static int hits_snake(struct place p, int from)
{
    for (int i = from; i < length; i++)
        if (snake[i].x == p.x && snake[i].y == p.y) return 1;
    return 0;
}

static void new_food(void)
{
    do {
        food.x = rand() % WIDTH;
        food.y = rand() % HEIGHT;
    } while (hits_snake(food, 0));
    draw(food, FOOD);
}

// Returns 0 if the player wants to end the program
static int play(void)
{
    int dx = 1, dy = 0;
    length = 4;
    points = 0;
    for (int i = 0; i < length; i++) snake[i] = (struct place){ 10 - i, HEIGHT / 2 };
    draw_field();
    for (int i = 0; i < length; i++) draw(snake[i], i ? SNAKE : HEAD);
    new_food();

    for (;;) {
        show_points();
        screen_update();
        usleep(points < 50 ? 120000 - points * 1500 : 45000);

        // Only one turn per step, otherwise the snake could run into itself
        int old_dx = dx, old_dy = dy;
        while (dx == old_dx && dy == old_dy && key_ready()) {
            unsigned key = key_read();
            int ascii = key & 0xFF;
            if (ascii == ESC || ascii == 3) return 0;       // 3 = Ctrl-C
            if (ascii == ' ') key_read();
            if (ascii != 0) continue;
            switch (key >> 8) {
                case UP:     if (!dy) dx = 0, dy = -1; break;
                case DOWN:   if (!dy) dx = 0, dy = 1;  break;
                case LEFTW:  if (!dx) dx = -1, dy = 0; break;
                case RIGHTW: if (!dx) dx = 1, dy = 0;  break;
            }
        }

        struct place next = { snake[0].x + dx, snake[0].y + dy }, end = snake[length - 1];
        int eats = next.x == food.x && next.y == food.y;
        for (int i = length - 1; i > 0; i--) snake[i] = snake[i - 1];
        if (next.x < 0 || next.x >= WIDTH || next.y < 0 || next.y >= HEIGHT
            || hits_snake(next, 1))
            return 1;
        draw(snake[0], SNAKE);
        snake[0] = next;
        if (eats && length < PLACES - 1) {
            snake[length++] = end;
            points++;
            if (points > best) best = points;
            new_food();
        } else {
            draw(end, NORMAL);
        }
        draw(snake[0], HEAD);
    }
}

int main(void)
{
    srand(time(0));
    screen_cursor(0, 0, 0);
    while (play()) {
        screen_text(25, 14, 0x4F, "  Game over. Again? (y/n)  ");
        screen_update();
        int key;
        do key = key_read() & 0xFF;
        while (key != 'y' && key != 'n' && key != ESC && key != 3);
        if (key != 'y') break;
    }
    screen_close();
    printf("Best result: %d\n", best);
    return 0;
}
