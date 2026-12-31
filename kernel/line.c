// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// line.c: enter a line and edit it
//
//   Left, Right           one character back, forward
//   Home, End             to the start, to the end
//   Backspace, Del        delete the character left of or under the cursor
//   Up, Down              earlier lines
//   Tab, Shift+Tab        complete names, next and previous, see complete.c
//   Esc                   clear the line

#include "bios.h"
#include "bdos.h"
#include "complete.h"

#define COLUMNS 80
#define MAX     256

// Earlier lines in a ring, the newest one is before history_next
#define HISTORY 32
static char history[HISTORY][MAX];
static int  history_next = 0, history_count = 0;

static char    *text;           // the line, without a final 0
static int      length;
static int      cursor;         // the cursor is before this character
static int      start;          // column in which the line starts
static int      cell;           // where it is on the screen, counted
                                // from column 0 of the first screen line

// ---- Display ----

static void print_number(int n)
{
    if (n >= 10) print_number(n / 10);
    bios.conout('0' + n % 10);
}

static void move(int n, char direction)
{
    if (n <= 0) return;
    print("\x1b[");
    print_number(n);
    bios.conout(direction);
}

static void go_to(int target)
{
    int rows = target / COLUMNS - cell / COLUMNS;
    int cols = target % COLUMNS - cell % COLUMNS;
    move(-rows, 'A');
    move(rows, 'B');
    if (cols == -1) bios.conout('\b');
    else            move(-cols, 'D');
    move(cols, 'C');
    cell = target;
}

// Break the line ourselves at the end. This way the calculation is right even
// if the window of a terminal is wider
static void show(char c)
{
    bios.conout(c);
    if (++cell % COLUMNS == 0) print("\r\n");
}

static int width(char c)
{
    return c == 0x1A ? 2 : 1;           // Ctrl-Z appears as ^Z
}

static int cell_of(int position)
{
    int n = start;
    for (int i = 0; i < position; i++) n += width(text[i]);
    return n;
}

// Redraw from character from on, the line used to end at old_end
static void redraw(int from, int old_end)
{
    go_to(cell_of(from));
    for (int i = from; i < length; i++) {
        if (text[i] == 0x1A) {
            show('^');
            show('Z');
        } else {
            show(text[i]);
        }
    }
    while (cell < old_end) show(' ');
    go_to(cell_of(cursor));
}

// ---- Editing ----

static void insert(char c, int max)
{
    if (length >= max) return;
    int old_end = cell_of(length);
    for (int i = length; i > cursor; i--) text[i] = text[i - 1];
    text[cursor++] = c;
    length++;
    redraw(cursor - 1, old_end);
}

static void delete(int position)
{
    if (position < 0 || position >= length) return;
    int old_end = cell_of(length);
    length--;
    for (int i = position; i < length; i++) text[i] = text[i + 1];
    cursor = position;
    redraw(position, old_end);
}

static void replace(const char *s, int max)
{
    int old_end = cell_of(length);
    go_to(start);                       // while cell_of is still correct
    for (length = 0; s[length] && length < max; length++)
        text[length] = s[length];
    cursor = length;
    redraw(0, old_end);
}

// Complete the name before the cursor
static void complete(struct completion *c, int again, int direction, int max)
{
    char s[MAX];
    if (!again) complete_begin(c, text, cursor);
    int size = max - (length - (cursor - c->start)) + 1;
    if (complete_next(c, direction, s, size) != 0) return;

    int n = 0, old_end = cell_of(length), rest = length - cursor;
    while (s[n]) n++;
    int to = c->start + n;              // what follows moves here
    if (to > cursor)
        for (int i = rest - 1; i >= 0; i--) text[to + i] = text[cursor + i];
    else
        for (int i = 0; i < rest; i++)      text[to + i] = text[cursor + i];
    for (int i = 0; i < n; i++) text[c->start + i] = s[i];
    length = to + rest;
    cursor = to;
    redraw(c->start, old_end);
}

// ---- Earlier lines ----

// which one counted from the end, 1 = the newest
static char *old_line(int back)
{
    return history[(history_next - back + HISTORY) % HISTORY];
}

static void copy(char *to)
{
    for (int i = 0; i < length; i++) to[i] = text[i];
    to[length] = 0;
}

static void remember(void)
{
    if (length == 0) return;
    if (history_count > 0) {            // remember the same line only once
        const char *last = old_line(1);
        int i = 0;
        while (i < length && last[i] == text[i]) i++;
        if (i == length && last[i] == 0) return;
    }
    copy(history[history_next]);
    history_next = (history_next + 1) % HISTORY;
    if (history_count < HISTORY) history_count++;
}

// ---- Keys ----

enum { OTHER, BACKTAB, UP, DOWN, LEFT, RIGHT, HOME, END, DELETE, ESCAPE };

// Read the rest of an ESC sequence
static int special_key(void)
{
    char c = next_sequence_key();
    if (c == 0) return ESCAPE;
    if (c != '[' && c != 'O') return OTHER;     // Alt with a key

    int number = 0, first = 1;
    while ((c = next_sequence_key()) != 0 && c < '@') {
        if (c == ';') first = 0;
        else if (first && c >= '0' && c <= '9' && number < 100)
            number = number * 10 + c - '0';
    }
    switch (c) {
        case 'A': return UP;
        case 'B': return DOWN;
        case 'C': return RIGHT;
        case 'D': return LEFT;
        case 'H': return HOME;
        case 'F': return END;
        case 'Z': return BACKTAB;
        case '~':
            if (number == 1 || number == 7) return HOME;
            if (number == 4 || number == 8) return END;
            if (number == 3)                return DELETE;
    }
    return OTHER;
}

int read_line(uint8_t *buf, int in_shell)
{
    static struct completion completion;
    int again = 0;                      // last key was Tab, too
    static char draft[MAX];             // what was there before browsing
    int back = 0;                       // 0 = this line, 1 = previous, ...
    int max = buf[0] - 1;               // without a final 0

    if (buf[0] == 0) return 0;
    text   = (char *)&buf[2];
    length = cursor = 0;
    start  = cell = bios.column();
    if (start == COLUMNS) print("\r\n");        // prompt fills the line

    for (;;) {
        // Only show messages while nothing has been typed yet. After that the
        // line counts as empty, and COMMAND.COM shows the prompt again
        if (in_shell && length == 0 && !key_or_message()) {
            if (print_waiting() == WAITING_SERIAL) {
                print_collected_serial();
                continue;
            }
            buf[1] = buf[2] = 0;
            print("\r\n");
            print_collected();
            return 0;
        }
        char c = read_key();
        if (c == '\r') break;
        if (c == CTRL_C) {
            go_to(cell_of(length));
            buf[1] = buf[2] = 0;
            print("^C\r\n");
            return ERR_BREAK;
        }
        if (c == '\b' || c == 0x7F) {
            again = 0;
            delete(cursor - 1);
            continue;
        }
        if (c != 0x1B) {
            if ((uint8_t)c >= 0x20 || c == 0x1A) insert(c, max);
            if (c == '\t' && in_shell) complete(&completion, again, 1, max);
            again = c == '\t';
            continue;
        }

        int key = special_key();
        if (key == BACKTAB && in_shell) complete(&completion, again, -1, max);
        again = key == BACKTAB;
        switch (key) {
            case LEFT:   if (cursor > 0) cursor--;          break;
            case RIGHT:  if (cursor < length) cursor++;     break;
            case HOME:   cursor = 0;                        break;
            case END:    cursor = length;                   break;
            case DELETE: delete(cursor);                    break;
            case ESCAPE: replace("", max);  back = 0;       break;
            case UP:
            case DOWN:
                if (!in_shell) break;
                if (key == UP ? back == history_count : back == 0) break;
                if (back == 0) copy(draft);
                back += key == UP ? 1 : -1;
                replace(back ? old_line(back) : draft, max);
                break;
        }
        go_to(cell_of(cursor));
    }

    go_to(cell_of(length));
    print("\r\n");
    if (in_shell) remember();
    buf[1] = length;
    text[length] = 0;
    return 0;
}
