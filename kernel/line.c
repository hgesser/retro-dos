// Retro-DOS
// line.c: eine Zeile eingeben und dabei bearbeiten
//
//   Pfeil links, rechts   Zeichen vor, zurück
//   Pos1, Ende            an den Anfang, ans Ende
//   Backspace, Entf       Zeichen links oder unter dem Cursor löschen
//   Pfeil hoch, runter    frühere Zeilen
//   Tab, Umschalt+Tab     Namen ergänzen, nächster und voriger
//   Esc                   Zeile leeren

#include "bios.h"
#include "bdos.h"
#include "complete.h"

#define COLUMNS 80
#define MAX     256

// Frühere Zeilen im Kreis, die neueste steht vor history_next
#define HISTORY 32
static char history[HISTORY][MAX];
static int  history_next = 0, history_count = 0;

static char    *text;           // die Zeile, ohne Ende-Null
static int      length;
static int      cursor;         // vor diesem Zeichen steht der Cursor
static int      start;          // Spalte, in der die Zeile beginnt
static int      cell;           // wo er auf dem Bildschirm steht, gezählt
                                // ab Spalte 0 der ersten Bildschirmzeile

// ---- Anzeige ----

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

// Am Zeilenende selbst umbrechen. So stimmt die Rechnung auch, wenn das
// Fenster eines Terminals breiter ist
static void show(char c)
{
    bios.conout(c);
    if (++cell % COLUMNS == 0) print("\r\n");
}

static int width(char c)
{
    return c == 0x1A ? 2 : 1;           // Strg-Z erscheint als ^Z
}

static int cell_of(int position)
{
    int n = start;
    for (int i = 0; i < position; i++) n += width(text[i]);
    return n;
}

// Ab Zeichen from neu zeichnen, die Zeile endete vorher bei old_end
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

// ---- Ändern ----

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
    go_to(start);                       // solange cell_of noch stimmt
    for (length = 0; s[length] && length < max; length++)
        text[length] = s[length];
    cursor = length;
    redraw(0, old_end);
}

// Name vor dem Cursor ergänzen
static void complete(struct completion *c, int again, int direction, int max)
{
    char s[MAX];
    if (!again) complete_begin(c, text, cursor);
    int size = max - (length - (cursor - c->start)) + 1;
    if (complete_next(c, direction, s, size) != 0) return;

    int n = 0, old_end = cell_of(length), rest = length - cursor;
    while (s[n]) n++;
    int to = c->start + n;              // hierhin rückt, was dahinter steht
    if (to > cursor)
        for (int i = rest - 1; i >= 0; i--) text[to + i] = text[cursor + i];
    else
        for (int i = 0; i < rest; i++)      text[to + i] = text[cursor + i];
    for (int i = 0; i < n; i++) text[c->start + i] = s[i];
    length = to + rest;
    cursor = to;
    redraw(c->start, old_end);
}

// ---- Frühere Zeilen ----

// die wievielte von hinten, 1 = die neueste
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
    if (history_count > 0) {            // zweimal dasselbe nur einmal merken
        const char *last = old_line(1);
        int i = 0;
        while (i < length && last[i] == text[i]) i++;
        if (i == length && last[i] == 0) return;
    }
    copy(history[history_next]);
    history_next = (history_next + 1) % HISTORY;
    if (history_count < HISTORY) history_count++;
}

// ---- Tasten ----

enum { OTHER, BACKTAB, UP, DOWN, LEFT, RIGHT, HOME, END, DELETE, ESCAPE };

// Rest einer ESC-Folge lesen
static int special_key(void)
{
    char c = next_sequence_key();
    if (c == 0) return ESCAPE;
    if (c != '[' && c != 'O') return OTHER;     // Alt mit einer Taste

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
    int again = 0;                      // letzte Taste war auch Tab
    static char draft[MAX];             // was vor dem Blättern da stand
    int back = 0;                       // 0 = diese Zeile, 1 = vorige, ...
    int max = buf[0] - 1;               // ohne Ende-Null

    if (buf[0] == 0) return 0;
    text   = (char *)&buf[2];
    length = cursor = 0;
    start  = cell = bios.column();
    if (start == COLUMNS) print("\r\n");        // Prompt füllt die Zeile

    for (;;) {
        // Meldungen nur zeigen, solange noch nichts getippt ist. Danach gilt
        // die Zeile als leer, und COMMAND.COM zeigt den Prompt noch einmal
        if (in_shell && length == 0 && !key_or_message()) {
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
