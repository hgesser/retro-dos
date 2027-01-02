// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// command.c

#include <nls.h>
#include <process.h>
#include <stdint.h>
#include "bdos.h"
#include "version.h"

#define LINE_SIZE 255           // line with final 0, 0Ah cannot do more
#define SCREEN_WIDTH 80

// Comparison that ignores upper and lower case
static int equal(const char *a, const char *b)
{
    for (;; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? *a + ('a' - 'A') : *a;
        char y = *b >= 'A' && *b <= 'Z' ? *b + ('a' - 'A') : *b;
        if (x != y) return 0;
        if (x == 0) return 1;
    }
}

static int length(const char *s)
{
    int n = 0;
    while (s[n]) n++;
    return n;
}

static void copy(char *dst, const char *src)
{
    while ((*dst++ = *src++))
        ;
}

// Output for programs, goes through the BDOS
static void out(const char *s)
{
    bdos_call(0x09, (uint64_t)s);
}

static void out_line(const char *s)
{
    out(s);
    out("\r\n");
}

// Was Ctrl-C pressed? Stays that way until the main loop deals with it
static int break_pressed(void)
{
    return bdos_call(0x33, BREAK_QUERY) != 0;
}

// ---- Colors ----

// Numbers as on the PC: 0 to 15, background * 16 + foreground. -1 = default
// color, only the BIOS or the terminal knows it
static int color = -1;

#define COLOR_DIR "\x1b[1;36m"          // bright cyan
#define COLOR_COM "\x1b[1;32m"          // bright green
#define COLOR_BAT "\x1b[1;33m"          // yellow

// Does the output go to the screen? Color codes do not belong in files and
// pipes
static int is_console(void)
{
    return bdos_call(0x44, HANDLE_OUT) == 1;
}

static void out_color(int c, int bright, int dark)
{
    static const char ansi[] = "04261537";      // PC color -> ANSI color
    int base = c & 8 ? bright : dark;
    if (base >= 100) bdos_call(0x02, '1');
    bdos_call(0x02, '0' + base / 10 % 10);
    bdos_call(0x02, ansi[c & 7]);
}

// back to the color set by color
static void normal_color(void)
{
    if (!is_console()) return;
    out("\x1b[0");
    if (color >= 0) {
        out(";");
        out_color(color & 15, 90, 30);
        out(";");
        out_color(color >> 4, 100, 40);
    }
    out("m");
}

static void spaces(int n)
{
    while (n-- > 0)
        bdos_call(0x02, ' ');
}

static void out_left(const char *s, int width)
{
    out(s);
    spaces(width - length(s));
}

// Number, right-aligned with thousands separators
static void out_num(uint64_t n, int width)
{
    char buf[32];
    char *p = &buf[31];
    char separator = nls_thousands();
    int digits = 0;

    *p = 0;
    do {
        if (digits > 0 && digits % 3 == 0) *--p = separator;
        *--p = '0' + n % 10;
        n /= 10;
        digits++;
    } while (n > 0);
    spaces(width - length(p));
    out(p);
}

static void out_2(unsigned n)           // two digits
{
    bdos_call(0x02, '0' + n / 10 % 10);
    bdos_call(0x02, '0' + n % 10);
}

// copy the next word to dst, returns the rest of the line. "..." keeps spaces
// together, a / starts a new word
static const char *word(char *dst, const char *s)
{
    int quoted = 0, n = 0;

    while (*s == ' ') s++;
    while (*s && (quoted || *s != ' ')) {
        if (*s == '"') {
            quoted = !quoted;
            s++;
            continue;
        }
        if (*s == '/' && n > 0 && !quoted) break;
        dst[n++] = *s++;
    }
    dst[n] = 0;
    while (*s == ' ') s++;
    return s;
}

static uint64_t find_first(const char *pattern, struct find_data *f)
{
    return bdos_call2(0x4E, (uint64_t)pattern, (uint64_t)f);
}

static uint64_t find_next(struct find_data *f)
{
    return bdos_call(0x4F, (uint64_t)f);
}

static int is_separator(char c)
{
    return c == '\\' || c == '/';
}

// Position after the last \ or : of a path
static char *last_part(char *path)
{
    char *last = path;
    for (; *path; path++)
        if (is_separator(*path) || *path == ':')
            last = path + 1;
    return last;
}

// Complete the pattern for dir:
// "" -> "*.*", "games" -> "games\*.*", "hello" -> "hello.*"
static void complete_pattern(char *pattern)
{
    char *last = last_part(pattern);
    char *end = last + length(last);

    if (*last == 0) {
        copy(last, "*.*");
        return;
    }
    int64_t attr = bdos_call(0x43, (uint64_t)pattern);
    if (attr >= 0 && (attr & FILE_DIR)) {
        copy(end, "\\*.*");
        return;
    }
    while (*last && *last != '.') last++;
    if (*last == 0) copy(end, ".*");
}

static const char *extension(const char *path);

// Name in the color of its kind, /w shows directories in [ ]
static void dir_name(const struct find_data *f, int colors, int brackets)
{
    const char *c = "";
    if (f->attr & FILE_DIR)                     c = COLOR_DIR;
    else if (equal(extension(f->name), ".com")) c = COLOR_COM;
    else if (equal(extension(f->name), ".exe")) c = COLOR_COM;
    else if (equal(extension(f->name), ".bat")) c = COLOR_BAT;

    brackets = brackets && (f->attr & FILE_DIR);
    if (colors) out(c);
    if (brackets) out("[");
    out(f->name);
    if (brackets) out("]");
    if (colors && *c) normal_color();
}

// one line: date, time, size, (short name,) name
static void dir_line(const struct find_data *f, int show_short, int colors)
{
    char date[11];
    out(nls_date(date, 1980 + (f->date >> 9), f->date >> 5 & 15, f->date & 31));
    out("  ");
    out_2(f->time >> 11);       out(":");
    out_2(f->time >> 5 & 63);

    if (f->attr & FILE_DIR) out("          <DIR>");
    else                    out_num(f->size, 15);
    out("  ");
    if (show_short) {
        int same = equal(f->name, f->short_name);
        out(same ? "" : f->short_name);
        spaces(14 - (same ? 0 : length(f->short_name)));
    }
    dir_name(f, colors, 0);
    out("\r\n");
}

// Width of a name in dir /w, directories are in [ ]
static int wide_length(const struct find_data *f)
{
    return length(f->name) + (f->attr & FILE_DIR ? 2 : 0);
}

// dir does not show hidden files. But it does show "." and "..", macOS just
// marks them as hidden, too
static int visible(const struct find_data *f)
{
    return !(f->attr & FILE_HIDDEN) || equal(f->name, ".")
           || equal(f->name, "..");
}

static void dir(const char *args)
{
    char pattern[LINE_SIZE + 8];
    char w[LINE_SIZE];
    int wide = 0, show_short = 0;

    pattern[0] = 0;
    while (*args) {
        args = word(w, args);
        if (equal(w, "/w")) {
            wide = 1;
        } else if (equal(w, "/x")) {
            show_short = 1;
        } else if (w[0] == '/') {
            out(_("Invalid parameter: "));
            out(w);
            out("\r\n");
            return;
        } else {
            copy(pattern, w);
        }
    }

    // Header
    char full[PATH_SIZE];
    complete_pattern(pattern);
    int64_t error = bdos_call2(0x60, (uint64_t)pattern, (uint64_t)full);
    if (error != 0) {
        out_line(error == -2 ? _("Invalid drive") : _("Path not found"));
        return;
    }
    char letter[] = { full[0], 0 };
    char *end = last_part(full);
    if (end > full + 3) end--;              // \ at the end only for "A:\"
    *end = 0;

    struct drive_info drive;
    bdos_call2(0x36, letter[0] - 'A' + 1, (uint64_t)&drive);
    out(_(" Volume in drive "));
    out(letter);
    out(drive.label[0] ? _(": is ") : _(": has no name"));
    out_line(drive.label);
    out(_(" Directory of "));
    out_line(full);
    out("\r\n");

    struct find_data f;

    // Column width for /w: the longest name determines it
    int width = 16, columns = 1, column = 0;
    if (wide) {
        for (uint64_t r = find_first(pattern, &f); r == 0; r = find_next(&f))
            if (visible(&f) && wide_length(&f) + 2 > width)
                width = wide_length(&f) + 2;
        if (width < SCREEN_WIDTH)
            columns = SCREEN_WIDTH / width;
    }

    int colors = is_console();
    unsigned files = 0, dirs = 0;
    uint64_t bytes = 0;
    for (uint64_t r = find_first(pattern, &f); r == 0; r = find_next(&f)) {
        if (break_pressed()) {
            out("\r\n");
            return;
        }
        if (!visible(&f)) continue;
        if (f.attr & FILE_DIR) {
            dirs++;
        } else {
            files++;
            bytes += f.size;
        }
        if (!wide) {
            dir_line(&f, show_short, colors);
            continue;
        }
        dir_name(&f, colors, 1);
        if (++column == columns) {
            out("\r\n");
            column = 0;
        } else {
            spaces(width - wide_length(&f));
        }
    }
    if (column > 0) out("\r\n");

    if (files + dirs == 0) {
        out_line(_("File not found"));
        return;
    }
    out_num(files, 9);
    out_left(_(" file(s)"), 16);
    out_num(bytes, 15);
    out_line(_(" bytes"));
    out_num(dirs, 9);
    out_left(_(" directory(ies)"), 16);
    out_num(drive.free, 15);
    out_line(_(" bytes free"));
}

// print the current path, drive: 0 = current drive, 1 = A:, ...
static void out_path(int drive)
{
    char path[PATH_SIZE];
    if (bdos_call2(0x47, drive, (uint64_t)path) != 0) {
        out(_("Invalid drive"));
        return;
    }
    if (drive == 0) drive = bdos_call(0x19, 0) + 1;
    bdos_call(0x02, 'A' + drive - 1);
    out(":\\");
    out(path);
}

static int is_letter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// Drive for "b:", 1 = A:, ...; 0 = something else
static int drive_name(const char *s)
{
    if (!is_letter(s[0]) || s[1] != ':' || s[2] != 0) return 0;
    return (s[0] | 0x20) - 'a' + 1;
}

static void cd(const char *args)
{
    char path[LINE_SIZE];
    word(path, args);

    if (path[0] == 0 || drive_name(path)) {     // only show
        out_path(drive_name(path));
        out("\r\n");
        return;
    }
    int64_t error = bdos_call(0x3B, (uint64_t)path);
    if (error != 0)
        out_line(error == -2 ? _("Invalid drive") : _("Invalid directory"));
}

static uint64_t result = 0;     // of the last program, or 1 after an error of our own commands.
                                // Only for "command /c"

static void out_error(int64_t error)
{
    result = 1;
    const char *text;
    switch (error) {
        case ERR_DRIVE:     text = _("Invalid drive");                      break;
        case ERR_PATH:      text = _("Path not found");                     break;
        case ERR_TOO_MANY:  text = _("Too many open files");                break;
        case ERR_ACCESS:    text = _("Access denied");                      break;
        case ERR_NAME:      text = _("Invalid file name");                  break;
        case ERR_FULL:      text = _("Disk full");                          break;
        case ERR_BREAK:     text = _("Cancelled");                          break;
        case ERR_EXISTS:    text = _("Name already exists");                break;
        case ERR_NOT_EMPTY: text = _("Directory is not empty");             break;
        case ERR_FORMAT:    text = _("Not a program, or damaged"); break;
        case ERR_FOREIGN:   text = _("x86.com is missing, it runs MS-DOS programs"); break;
        case ERR_VERSION:   text = _("The program needs a newer Retro-DOS"); break;
        case ERR_MEMORY:    text = _("Not enough memory");                  break;
        case ERR_CURRENT:   text = _("Directory is a current directory");   break;
        case ERR_DEVICE:    text = _("Not possible across drives");         break;
        default:            text = _("File not found");
    }
    out_line(text);
}

// Show a text file
static void type(const char *args)
{
    char path[LINE_SIZE];
    char in[512], text[512 + 8];
    int  used = 0;                      // characters in text
    int  column = 0;
    char last = 0;
    int64_t n = 0;

    word(path, args);
    if (path[0] == 0) {
        out_line(_("File name missing"));
        return;
    }
    int64_t handle = bdos_call2(0x3D, (uint64_t)path, OPEN_READ);
    if (handle < 0) {
        out_error(handle);
        return;
    }

    int done = 0;
    while (!done && !break_pressed()
           && (n = bdos_call3(0x3F, handle, (uint64_t)in, sizeof in)) > 0) {
        for (int i = 0; i < n; i++) {
            char c = in[i];
            if (c == 0x1A) {            // Ctrl-Z: end of text in CP/M and DOS
                done = 1;
                break;
            }
            if (c == '\t') {            // to the next column divisible by 8
                do {
                    text[used++] = ' ';
                    column++;
                } while (column % 8 != 0);
            } else {
                if (c == '\n' && last != '\r') {   // line end of the Mac
                    text[used++] = '\r';
                    column = 0;
                }
                text[used++] = c;
                if (c == '\r') column = 0;
                else if (c != '\n') column++;
            }
            last = c;
            if (used >= 512) {
                bdos_call3(0x40, HANDLE_OUT, (uint64_t)text, used);
                used = 0;
            }
        }
    }
    bdos_call3(0x40, HANDLE_OUT, (uint64_t)text, used);
    bdos_call(0x3E, handle);
    if (column > 0) out("\r\n");
    if (n < 0) out_line(_("Read error"));
}

static int is_dir(const char *path)
{
    int64_t attr = bdos_call(0x43, (uint64_t)path);
    return attr >= 0 && (attr & FILE_DIR);
}

static int has_wildcard(const char *s)
{
    for (; *s; s++)
        if (*s == '*' || *s == '?') return 1;
    return 0;
}

// A directory as source means everything in it
static void add_all_files(char *path)
{
    char *last = last_part(path);
    if (*last == 0)        copy(last, "*.*");
    else if (is_dir(path)) copy(path + length(path), "\\*.*");
}

// Answer a question with one key, for the result see nls_answer
static char ask(const char *question)
{
    out(question);
    char c = bdos_call(0x01, 0);
    out("\r\n");
    return nls_answer(c);
}

// May target be overwritten? *all remembers "all"
static int may_overwrite(const char *target, int *all)
{
    if (*all) return 1;
    out(target);
    char c = ask(_(": overwrite (Yes/No/All)? "));
    if (c == 'a') *all = 1;
    return c == 'a' || c == 'y';
}

// copy one file, f = information about the source or 0. 0 = OK
static int copy_file(const char *from, const char *to,
                     const struct find_data *f)
{
    static char buf[32768];         // large pieces are much faster on USB sticks
    int64_t error = 0, n;

    int64_t in = bdos_call2(0x3D, (uint64_t)from, OPEN_READ);
    if (in < 0) {
        out_error(in);
        return -1;
    }
    int64_t target = bdos_call2(0x3C, (uint64_t)to, 0);
    if (target < 0) {
        out_error(target);
        bdos_call(0x3E, in);
        return -1;
    }
    while ((n = bdos_call3(0x3F, in, (uint64_t)buf, sizeof buf)) > 0) {
        int64_t written = bdos_call3(0x40, target, (uint64_t)buf, n);
        if (written != n) {
            error = written < 0 ? written : ERR_FULL;
            break;
        }
    }
    if (n < 0) error = n;
    if (f && target > HANDLE_ERR)           // the copy keeps the time
        bdos_call3(0x57, target, f->date, f->time);
    bdos_call(0x3E, in);
    int64_t closed = bdos_call(0x3E, target);
    if (error == 0) error = closed;

    if (error != 0) {
        out_error(error);
        if (target > HANDLE_ERR)
            bdos_call(0x41, (uint64_t)to);  // remove the half-finished copy
        return -1;
    }
    return 0;
}

static void copy_command(const char *args)
{
    char from[LINE_SIZE + 8], to[LINE_SIZE + 8];
    char source[LINE_SIZE + 24], target[LINE_SIZE + 264];
    char full_source[PATH_SIZE], full_target[PATH_SIZE];
    struct find_data f;
    unsigned copied = 0;
    int all = 0;                            // do not ask again

    args = word(from, args);
    args = word(to, args);
    if (from[0] == 0) {
        out_line(_("File name missing"));
        return;
    }
    if (*args) {
        out_line(_("Too many parameters"));
        return;
    }

    // Target: directory (then with \ at the end) or file name
    int to_dir = *last_part(to) == 0;
    if (!to_dir && is_dir(to)) {
        copy(to + length(to), "\\");
        to_dir = 1;
    }
    if (equal(from, "con")) {
        if (to_dir)
            out_line(_("File name missing"));
        else if (copy_file(from, to, 0) == 0) {
            out_num(1, 9);
            out_line(_(" file(s) copied"));
        }
        return;
    }
    add_all_files(from);
    if (has_wildcard(from) && !to_dir && !equal(to, "con")) {
        out_line(_("Target is not a directory"));
        return;
    }

    int64_t r = find_first(from, &f);
    if (r != 0) {
        out_error(r);
        return;
    }
    char *source_name = source + (last_part(from) - from);
    copy(source, from);
    for (; r == 0; r = find_next(&f)) {
        if (break_pressed()) break;
        if (f.attr & (FILE_HIDDEN | FILE_DIR)) continue;
        copy(source_name, f.name);
        copy(target, to);
        if (to_dir) copy(target + length(target), f.name);
        if (has_wildcard(from)) {
            out(f.name);
            out("\r\n");
        }

        if (bdos_call2(0x60, (uint64_t)source, (uint64_t)full_source) == 0
            && bdos_call2(0x60, (uint64_t)target, (uint64_t)full_target) == 0
            && equal(full_source, full_target)) {
            out_line(_("File cannot be copied onto itself"));
            continue;
        }
        copy(source_name, f.short_name);    // it is always unique
        int64_t attr = bdos_call(0x43, (uint64_t)target);
        if (attr >= 0 && !(attr & FILE_DIR) && !may_overwrite(target, &all))
            continue;
        if (copy_file(source, target, &f) != 0) break;
        copied++;
    }
    out_num(copied, 9);
    out_line(_(" file(s) copied"));
}

static void del(const char *args)
{
    char pattern[LINE_SIZE + 8], path[LINE_SIZE + 24];
    struct find_data f;
    unsigned found = 0;

    args = word(pattern, args);
    if (pattern[0] == 0) {
        out_line(_("File name missing"));
        return;
    }
    if (*args) {
        out_line(_("Too many parameters"));
        return;
    }
    add_all_files(pattern);
    char *last = last_part(pattern);
    if (equal(last, "*.*") || equal(last, "*")) {
        out_line(_("All files in the directory will be deleted!"));
        if (ask(_("Are you sure (Y/N)? ")) != 'y') return;
    }

    copy(path, pattern);
    char *name = path + (last - pattern);
    int64_t r = find_first(pattern, &f);
    if (r != 0) {
        out_error(r);
        return;
    }
    for (; r == 0; r = find_next(&f)) {
        if (break_pressed()) break;
        if (f.attr & (FILE_HIDDEN | FILE_DIR)) continue;
        found++;
        copy(name, f.short_name);
        int64_t error = bdos_call(0x41, (uint64_t)path);
        if (error != 0) {
            out(f.name);
            out(": ");
            out_error(error);
        }
    }
    if (found == 0) out_line(_("File not found"));
}

// read exactly count words, returns 0 and prints a message if it does not fit
static int parameters(const char *args, int count, char *a, char *b)
{
    args = word(a, args);
    if (count > 1) args = word(b, args);
    if (a[0] == 0 || (count > 1 && b[0] == 0)) {
        out_line(_("Name missing"));
        return 0;
    }
    if (*args) {
        out_line(_("Too many parameters"));
        return 0;
    }
    return 1;
}

// md and rd
static void dir_command(int function, const char *args)
{
    char path[LINE_SIZE];
    if (!parameters(args, 1, path, 0)) return;
    int64_t error = bdos_call(function, (uint64_t)path);
    if (error != 0) out_error(error);
}

// Short names of all matches. ren and move collect them first, otherwise the
// search could find a file again that has just been renamed
#define MAX_NAMES 4096
static char names[MAX_NAMES][13];

// Directories only count without a pattern. Returns the number
static int collect(const char *pattern)
{
    struct find_data f;
    int n = 0;
    int64_t r = find_first(pattern, &f);
    if (r != 0) {
        out_error(r);
        return 0;
    }
    for (; r == 0; r = find_next(&f)) {
        if (f.attr & FILE_HIDDEN) continue;
        if ((f.attr & FILE_DIR) && has_wildcard(pattern)) continue;
        if (n == MAX_NAMES) {
            out_line(_("Too many files"));
            return 0;
        }
        copy(names[n++], f.short_name);
    }
    if (n == 0) out_line(_("File not found"));
    return n;
}

// Apply a pattern to a part of the name: * takes over the rest, ? one
// character. Returns the end of dst
static char *mask_part(char *dst, const char *mask, const char *mask_end,
                       const char *name, const char *name_end)
{
    for (; mask < mask_end; mask++) {
        if (*mask == '*') {
            while (name < name_end) *dst++ = *name++;
        } else if (*mask == '?') {
            if (name < name_end) *dst++ = *name++;
        } else {
            *dst++ = *mask;
            if (name < name_end) name++;
        }
    }
    return dst;
}

// "*.bak" and "letter.txt" -> "letter.bak". The parts before and after the last
// dot are replaced separately
static void apply_mask(char *dst, const char *mask, const char *name)
{
    const char *mask_end = mask + length(mask);
    const char *name_end = name + length(name);
    const char *mask_dot = mask_end, *name_dot = name_end;

    for (const char *s = mask; *s; s++)
        if (*s == '.') mask_dot = s;
    if (mask_dot < mask_end)                // otherwise the whole name counts
        for (const char *s = name; *s; s++)
            if (*s == '.') name_dot = s;

    dst = mask_part(dst, mask, mask_dot, name, name_dot);
    if (mask_dot < mask_end) {
        *dst++ = '.';
        if (name_dot < name_end) name_dot++;
        dst = mask_part(dst, mask_dot + 1, mask_end, name_dot, name_end);
    }
    *dst = 0;
}

static int64_t rename(const char *from, const char *to)
{
    return bdos_call2(0x56, (uint64_t)from, (uint64_t)to);
}

static void ren(const char *args)
{
    char from[LINE_SIZE], mask[LINE_SIZE];
    char source[LINE_SIZE + 16], target[2 * LINE_SIZE + 264];
    struct find_data f;

    if (!parameters(args, 2, from, mask)) return;
    if (last_part(mask) != mask) {          // move exists for that
        out_line(_("The new name must not contain a path"));
        return;
    }
    int n = collect(from);
    int path = last_part(from) - from;      // length of the path
    copy(source, from);
    copy(target, from);
    for (int i = 0; i < n; i++) {
        copy(source + path, names[i]);
        if (find_first(source, &f) != 0) continue;
        apply_mask(target + path, mask, f.name);
        int64_t error = rename(source, target);
        if (error != 0) {
            out(f.name);
            out(": ");
            out_error(error);
        }
    }
}

// move a file or directory, 1 = moved
static int move_file(const char *from, const char *to,
                     const struct find_data *f, int *all)
{
    int64_t error = rename(from, to);
    int64_t attr = bdos_call(0x43, (uint64_t)to);

    if (error == ERR_EXISTS || (error == ERR_DEVICE && attr >= 0)) {
        if ((f->attr & FILE_DIR) || attr < 0 || (attr & FILE_DIR)) {
            out_error(ERR_EXISTS);
            return 0;
        }
        if (!may_overwrite(to, all)) return 0;
    }
    if (error == ERR_EXISTS) {
        error = bdos_call(0x41, (uint64_t)to);
        if (error == 0) error = rename(from, to);
    } else if (error == ERR_DEVICE && !(f->attr & FILE_DIR)) {
        if (copy_file(from, to, f) != 0) return 0;
        error = bdos_call(0x41, (uint64_t)from);
    }
    if (error != 0) out_error(error);
    return error == 0;
}

static void move(const char *args)
{
    char from[LINE_SIZE], to[LINE_SIZE + 8];
    char source[LINE_SIZE + 16], target[LINE_SIZE + 264];
    struct find_data f;
    unsigned moved = 0;
    int all = 0;

    if (!parameters(args, 2, from, to)) return;
    int to_dir = *last_part(to) == 0;
    if (!to_dir && is_dir(to)) {
        copy(to + length(to), "\\");
        to_dir = 1;
    }
    if (has_wildcard(from) && !to_dir) {
        out_line(_("Target is not a directory"));
        return;
    }
    int n = collect(from);
    if (n == 0) return;
    int path = last_part(from) - from;
    copy(source, from);
    for (int i = 0; i < n; i++) {
        copy(source + path, names[i]);
        if (find_first(source, &f) != 0) continue;
        copy(target, to);
        if (to_dir) copy(target + length(target), f.name);
        if (has_wildcard(from)) {
            out(f.name);
            out("\r\n");
        }
        moved += move_file(source, target, &f, &all);
    }
    out_num(moved, 9);
    out_line(_(" file(s) or directory(ies) moved"));
}

// ---- Date and time ----

// Read a number and continue after it, -1 = no number
static int number(const char **s)
{
    int n = 0;
    if (**s < '0' || **s > '9') return -1;
    for (; **s >= '0' && **s <= '9'; (*s)++)
        if (n < 100000) n = n * 10 + **s - '0';
    return n;
}

// Read numbers with separators in between, "29.12.2026" or "15:36". Returns how
// many, 0 = wrong format
static int numbers(const char *s, const char *separators, int *value, int max)
{
    for (int n = 0; n < max; ) {
        if ((value[n++] = number(&s)) < 0) return 0;
        while (*s == ' ') s++;
        if (*s == 0) return n;

        const char *sep = separators;
        while (*sep && *sep != *s) sep++;
        if (*sep == 0) return 0;
        s++;
    }
    return 0;
}

static int parse_date(const char *s, struct date_time *t)
{
    int v[3];
    if (numbers(s, ".-/", v, 3) != 3) return ERR_INVALID;
    // "2026-12-29" and "29.12.2026" are clear in every language
    while (*s && *s != '.') s++;
    nls_date_order(v, v[0] > 31 ? 'y' : *s == '.' ? 'd' : 0);
    if (v[0] < 80)       v[0] += 2000;      // 26 -> 2026
    else if (v[0] < 100) v[0] += 1900;      // 95 -> 1995
    if (v[0] > 2099 || v[1] > 12 || v[2] > 31) return ERR_INVALID;
    t->year  = v[0];
    t->month = v[1];
    t->day   = v[2];
    return bdos_call(0x2B, (uint64_t)t);
}

static int parse_time(const char *s, struct date_time *t)
{
    int v[4] = { 0, 0, 0, 0 };
    int n = numbers(s, ":.,", v, 4);
    if (n < 2) return ERR_INVALID;
    for (int i = 0; i < 4; i++)
        if (v[i] > 99) return ERR_INVALID;
    t->hour      = v[0];
    t->minute    = v[1];
    t->second    = v[2];
    t->hundredth = v[3];
    return bdos_call(0x2D, (uint64_t)t);
}

static void out_date(const struct date_time *t)
{
    static const char *const days[] = { N_("Sun"), N_("Mon"), N_("Tue"),
        N_("Wed"), N_("Thu"), N_("Fri"), N_("Sat") };
    char date[11];
    out(_(days[t->weekday]));
    out(", ");
    out(nls_date(date, t->year, t->month, t->day));
}

static void out_time(const struct date_time *t)
{
    out_2(t->hour);         out(":");
    out_2(t->minute);       out(":");
    out_2(t->second);       bdos_call(0x02, nls_decimal());
    out_2(t->hundredth);
}

// date and time: without a value show it and ask, Enter changes nothing
static void date_time_command(const char *args, int is_date)
{
    uint8_t buf[2 + 32];
    struct date_time t;

    bdos_call(is_date ? 0x2A : 0x2C, (uint64_t)&t);
    if (*args == 0) {
        out(is_date ? _("Current date: ") : _("Current time: "));
        if (is_date) out_date(&t);
        else         out_time(&t);
        out("\r\n");
    }
    for (;;) {
        if (*args == 0) {
            out(is_date ? _("New date (YYYY-MM-DD): ")
                        : _("New time (HH:MM:SS): "));
            buf[0] = 32;
            bdos_call(0x0A, (uint64_t)buf);
            args = (const char *)&buf[2];
            while (*args == ' ') args++;
            if (*args == 0) return;
        }
        if ((is_date ? parse_date(args, &t) : parse_time(args, &t)) == 0)
            return;
        out_line(is_date ? _("Invalid date") : _("Invalid time"));
        args = "";
    }
}

// ---- Environment variables ----

// The place where the BDOS has put them, so that it finds PATH and LANG when Tab is
// pressed. For the layout see bdos.h
static char *env;

static char upper(char c)
{
    return c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c;
}

// Find the entry "NAME=...", 0 = does not exist
static char *find_env(const char *name)
{
    for (char *p = env; *p; p += length(p) + 1) {
        int i = 0;
        while (name[i] && p[i] == upper(name[i])) i++;
        if (name[i] == 0 && p[i] == '=') return p;
    }
    return 0;
}

static const char *get_env(const char *name)
{
    char *p = find_env(name);
    return p ? p + length(name) + 1 : 0;
}

// Set a variable, an empty value deletes it
static void set_env(const char *name, const char *value)
{
    int used = 0;
    while (env[used]) used += length(&env[used]) + 1;

    char *old = find_env(name);
    int old_size = old ? length(old) + 1 : 0;
    int new_size = *value ? length(name) + 1 + length(value) + 1 : 0;
    if (used - old_size + new_size + 1 > ENV_SIZE - PATH_SIZE - 4) {
        out_line(_("No more room for environment variables"));
        return;
    }
    if (old) {                          // the following ones move up
        for (char *p = old; p + old_size <= env + used; p++)
            *p = p[old_size];
        used -= old_size;
    }
    if (*value) {
        char *p = env + used;
        while (*name) *p++ = upper(*name++);
        *p++ = '=';
        copy(p, value);
        p[length(value) + 1] = 0;       // end of the list
    }
}

static void set(const char *args)
{
    char name[LINE_SIZE];
    int n = 0;

    if (*args == 0) {
        for (const char *p = env; *p; p += length(p) + 1) {
            out(p);
            out("\r\n");
        }
        return;
    }
    while (args[n] && args[n] != '=') {
        name[n] = args[n];
        n++;
    }
    const char *value = &args[n];
    while (n > 0 && name[n - 1] == ' ') n--;
    name[n] = 0;
    if (n == 0 || *value == 0) {
        out_line(_("Syntax error"));
        return;
    }
    set_env(name, value + 1);
}

static void path(const char *args)
{
    while (*args == ' ' || *args == '=') args++;
    if (*args) {
        set_env("PATH", equal(args, ";") ? "" : args);
        return;
    }
    const char *value = get_env("PATH");
    out(value ? "PATH=" : _("No search path"));
    out(value ? value : "");
    out("\r\n");
}

// Prompt according to the variable PROMPT
static void prompt(void)
{
    struct date_time t;
    const char *s = get_env("PROMPT");

    for (s = s ? s : "$p$g"; *s; s++) {
        if (*s != '$') {
            bdos_call(0x02, *s);
            continue;
        }
        if (*++s == 0) return;
        bdos_call(0x2A, (uint64_t)&t);
        switch (upper(*s)) {
            case 'P': out_path(0);                              break;
            case 'N': bdos_call(0x02, 'A' + bdos_call(0x19, 0)); break;
            case 'G': out(">");                                 break;
            case 'L': out("<");                                 break;
            case 'B': out("|");                                 break;
            case 'Q': out("=");                                 break;
            case '$': out("$");                                 break;
            case '_': out("\r\n");                              break;
            case 'H': out("\b \b");                             break;
            case 'D': out_date(&t);                             break;
            case 'T': out_time(&t);                             break;
            case 'E': out("\x1b");                               break;
            case 'V': out(OS_NAME " " OS_VERSION);              break;
        }
    }
}

// ---- Batch files ----

#define MAX_BATCH 8                     // call may nest this deep

static int echo_on = 1;                 // show commands before running them
static int echo_before;                 // how it was before the batch file
static int calling = 0;                 // a call is being executed

// The file is only open while a line is being read. So a command in it may even
// change the batch file itself, as in DOS
static struct batch {
    char     path[PATH_SIZE];           // complete, so cd does no harm
    uint32_t pos;                       // the next line starts here
    char     name[LINE_SIZE];           // %0, as typed
    char     args[LINE_SIZE];           // source of %1 to %9
    int      shift;                     // number of shifts
} batches[MAX_BATCH];
static int batch_count = 0;             // the last one is running, 0 = none

static struct batch *current_batch(void)
{
    return &batches[batch_count - 1];
}

static void start_batch(const char *path, const char *name, const char *args)
{
    if (batch_count == 0) {
        echo_before = echo_on;
        batch_count = 1;
    } else if (calling) {               // continues here afterwards
        if (batch_count == MAX_BATCH) {
            out_line(_("Too many nested batch files"));
            return;
        }
        batch_count++;
    }                                   // otherwise this ends the old one
    struct batch *b = current_batch();
    copy(b->path, path);
    copy(b->name, name);
    copy(b->args, args);
    b->pos = 0;
    b->shift = 0;
}

static void end_batch(void)
{
    if (--batch_count == 0) echo_on = echo_before;
}

// read the next line, lines that are too long get cut off. 0 = end
static int batch_line(char *line)
{
    struct batch *b = current_batch();
    char buf[128];
    int n = 0, any = 0, done = 0;
    int64_t got;

    int64_t handle = bdos_call2(0x3D, (uint64_t)b->path, OPEN_READ);
    if (handle < 0) {
        out_line(_("Batch file missing"));
        return 0;
    }
    bdos_call3(0x42, handle, b->pos, SEEK_FROM_START);
    while (!done && (got = bdos_call3(0x3F, handle, (uint64_t)buf,
                                      sizeof buf)) > 0) {
        for (int i = 0; i < got && !done; i++) {
            if (buf[i] == 0x1A) {       // Ctrl-Z, do not read on
                done = 1;
                break;
            }
            any = 1;
            b->pos++;
            if (buf[i] == '\n')
                done = 1;
            else if (buf[i] != '\r' && n < LINE_SIZE - 1)
                line[n++] = buf[i] == '\t' ? ' ' : buf[i];
        }
    }
    bdos_call(0x3E, handle);
    line[n] = 0;
    return any;
}

// Copy up to a space or to stop. Unlike word() this keeps quotes
static const char *raw_word(char *dst, const char *s, char stop)
{
    int quoted = 0;
    while (*s && (quoted || (*s != ' ' && *s != stop))) {
        if (*s == '"') quoted = !quoted;
        *dst++ = *s++;
    }
    *dst = 0;
    while (*s == ' ') s++;
    return s;
}

// Parameters %0 to %9 of the running batch file, "" = not given
static void parameter(char *dst, int nr)
{
    const struct batch *b = current_batch();
    const char *s = b->args;

    copy(dst, b->name);
    for (nr += b->shift; nr > 0; nr--)
        s = raw_word(dst, s, 0);
}

// replace %1, %NAME% and %%
static void expand(char *dst, const char *src)
{
    char word[LINE_SIZE];
    int n = 0;

    while (*src) {
        const char *value = word;
        word[0] = *src;
        word[1] = 0;
        if (*src++ == '%') {
            if (*src == '%') {
                src++;
            } else if (*src >= '0' && *src <= '9') {
                parameter(word, *src++ - '0');
            } else {
                int len = 0;
                while (src[len] && src[len] != '%') len++;
                if (src[len]) {         // otherwise just a single %
                    for (int i = 0; i < len; i++) word[i] = src[i];
                    word[len] = 0;
                    value = get_env(word);
                    if (!value) value = "";
                    src += len + 1;
                }
            }
        }
        while (*value && n < LINE_SIZE - 1) dst[n++] = *value++;
    }
    dst[n] = 0;
}

// jump to the line ":label"
static void goto_label(const char *args)
{
    char label[LINE_SIZE], line[LINE_SIZE], found[LINE_SIZE];

    if (batch_count == 0) return;
    word(label, *args == ':' ? args + 1 : args);
    current_batch()->pos = 0;
    while (label[0] && !break_pressed() && batch_line(line)) {
        const char *s = line;
        while (*s == ' ') s++;
        if (*s != ':') continue;
        word(found, s + 1);
        if (equal(found, label)) return;
    }
    if (break_pressed()) return;
    out_line(_("Label not found"));
    end_batch();
}

// ---- Programs and commands ----

// Extension of a name, "" = none
static const char *extension(const char *path)
{
    const char *dot = "";
    for (; *path; path++) {
        if (*path == '.') dot = path;
        if (is_separator(*path)) dot = "";
    }
    return dot;
}

// Find and start a program or batch file in a directory, 0 = found. Without an
// extension first .com, then .exe, then .bat
static int run_in(const char *dir, const char *cmd, const char *args)
{
    static const char endings[3][5] = { ".com", ".exe", ".bat" };
    char name[2 * LINE_SIZE + 8], full[PATH_SIZE];

    for (int i = 0; i < 3; i++) {
        copy(name, dir);
        copy(name + length(name), cmd);
        if (*extension(cmd) == 0)
            copy(name + length(name), endings[i]);
        else if (!equal(extension(cmd), endings[i]))
            continue;

        int64_t attr = bdos_call(0x43, (uint64_t)name);
        if (attr < 0 || (attr & FILE_DIR)) continue;
        if (i < 2) {
            int64_t error = run_program(name, args, env);
            if (error) out_error(error);
            return 0;
        }
        if (bdos_call2(0x60, (uint64_t)name, (uint64_t)full) != 0)
            return -1;
        start_batch(full, cmd, args);
        return 0;
    }
    return -1;
}

// look first where it says, so in the current directory, then in all
// directories in PATH, "a:\dos;a:\games"
static int run(char *cmd, const char *args)
{
    char dir[LINE_SIZE + 1];

    if (run_in("", cmd, args) == 0) return 0;
    if (last_part(cmd) != cmd) return -1;       // a path was given

    const char *s = get_env("PATH");
    while (s && *s) {
        int n = 0;
        for (; *s && *s != ';'; s++)
            if (n < LINE_SIZE - 1) dir[n++] = *s;
        if (*s) s++;
        if (n == 0) continue;
        if (!is_separator(dir[n - 1]) && dir[n - 1] != ':') dir[n++] = '\\';
        dir[n] = 0;
        if (run_in(dir, cmd, args) == 0) return 0;
    }
    return -1;
}

static void echo(const char *args)
{
    if (equal(args, "on")) {
        echo_on = 1;
    } else if (equal(args, "off")) {
        echo_on = 0;
    } else {
        if (*args) out(args);
        else       out(echo_on ? _("ECHO is on") : _("ECHO is off"));
        out("\r\n");
    }
}

static void pause(void)
{
    out(_("Press any key to continue . . . "));
    bdos_call(0x08, 0);
    out("\r\n");
}

static void cls(void)
{
    if (!is_console()) return;
    normal_color();
    out("\x1b[2J\x1b[H");               // erase everything, go to the top left
}

static int hex_digit(char c)
{
    c = upper(c);
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// color 1f: background 1 (blue), text f (white)
static void color_command(const char *args)
{
    if (*args == 0) {
        color = -1;
    } else {
        int b = hex_digit(args[0]);
        int f = b < 0 ? -1 : hex_digit(args[1]);
        if (f < 0 || (args[2] && args[2] != ' ') || f == b) {
            out_line(_("Usage: color [BT]  (B = background, T = text)"));
            out_line(_("  0 Black      1 Blue        2 Green        3 Cyan"));
            out_line(_("  4 Red        5 Magenta     6 Brown        7 Light gray"));
            out_line(_("  8 Gray       9 Light blue  a Light green  b Light cyan"));
            out_line(_("  c Light red  d Pink        e Yellow       f White"));
            return;
        }
        color = b << 4 | f;
    }
    normal_color();
}

static int run_line(const char *line);

// if [not] errorlevel 1 | exist file | a==b  command
static int if_command(const char *args)
{
    char left[LINE_SIZE], right[LINE_SIZE];
    struct find_data f;
    int not = 0, result;

    const char *rest = word(left, args);
    if (equal(left, "not")) {
        not = 1;
        args = rest;
        rest = word(left, args);
    }
    if (equal(left, "errorlevel")) {
        int level = number(&rest);
        if (level < 0) rest = "";
        result = (int)(bdos_call(0x4D, 0) & 0xFF) >= level;
        while (*rest == ' ') rest++;
    } else if (equal(left, "exist")) {
        rest = word(left, rest);
        result = find_first(left, &f) == 0;
    } else {
        rest = raw_word(left, args, '=');
        if (rest[0] == '=' && rest[1] == '=') {
            rest += 2;
            while (*rest == ' ') rest++;
            rest = raw_word(right, rest, 0);
        } else {
            rest = "";
        }
        result = 1;                     // case matters here
        for (int i = 0; *rest && result; i++) {
            result = left[i] == right[i];
            if (left[i] == 0) break;
        }
    }
    if (*rest == 0) {
        out_line(_("Syntax error"));
        return 0;
    }
    return result != not ? run_line(rest) : 0;
}

// run a line, 1 = exit was in it
static int execute(const char *line)
{
    char cmd[LINE_SIZE];

    while (*line == ' ') line++;
    const char *args = word(cmd, line);

    // "cd.." and "cd\dos" also work without a space
    if ((cmd[0] | 0x20) == 'c' && (cmd[1] | 0x20) == 'd'
        && (cmd[2] == '.' || cmd[2] == '\\')) {
        cd(&cmd[2]);
        return 0;
    }
    // "echo." prints an empty line, "echo.on" the word. "path=..." also works
    // without a space
    if (length(cmd) > 4 && (cmd[4] == '.' || cmd[4] == '=')) {
        char c = cmd[4];
        cmd[4] = 0;
        if (c == '.' && equal(cmd, "echo")) {
            out(line + 5);
            out("\r\n");
            return 0;
        }
        if (c == '=' && equal(cmd, "path")) {
            path(line[5] ? line + 5 : ";");
            return 0;
        }
        cmd[4] = c;
    }

    if (*cmd == 0 || *cmd == ':') {
        ;                               // empty line or label
    } else if (equal(cmd, "exit")) {
        return 1;
    } else if (equal(cmd, "cls")) {
        cls();
    } else if (equal(cmd, "color")) {
        color_command(args);
    } else if (equal(cmd, "ver")) {
        out(OS_NAME " " OS_VERSION "\r\n");
    } else if (equal(cmd, "echo")) {
        echo(args);
    } else if (equal(cmd, "rem")) {
        ;                               // remark
    } else if (equal(cmd, "pause")) {
        pause();
    } else if (equal(cmd, "set")) {
        set(args);
    } else if (equal(cmd, "path")) {
        path(args);
    } else if (equal(cmd, "prompt")) {
        set_env("PROMPT", args);
    } else if (equal(cmd, "if")) {
        return if_command(args);
    } else if (equal(cmd, "goto")) {
        goto_label(args);
    } else if (equal(cmd, "call")) {
        calling = 1;
        int end = execute(args);
        calling = 0;
        return end;
    } else if (equal(cmd, "shift")) {
        if (batch_count > 0) current_batch()->shift++;
    } else if (equal(cmd, "date")) {
        date_time_command(args, 1);
    } else if (equal(cmd, "time")) {
        date_time_command(args, 0);
    } else if (equal(cmd, "dir")) {
        dir(args);
    } else if (equal(cmd, "type")) {
        type(args);
    } else if (equal(cmd, "copy")) {
        copy_command(args);
    } else if (equal(cmd, "del") || equal(cmd, "erase")) {
        del(args);
    } else if (equal(cmd, "md") || equal(cmd, "mkdir")) {
        dir_command(0x39, args);
    } else if (equal(cmd, "rd") || equal(cmd, "rmdir")) {
        dir_command(0x3A, args);
    } else if (equal(cmd, "ren") || equal(cmd, "rename")) {
        ren(args);
    } else if (equal(cmd, "move")) {
        move(args);
    } else if (equal(cmd, "cd") || equal(cmd, "chdir")) {
        cd(args);
    } else if (drive_name(cmd)) {
        if (bdos_call(0x0E, drive_name(cmd) - 1) != 0)
            out_line(_("Invalid drive"));
    } else if (run(cmd, args) == 0) {
        result = bdos_call(0x4D, 0);
    } else {
        result = 127;                   // as in Unix
        out(_("Unknown command: "));
        out(cmd);
        out("\r\n");
    }
    return 0;
}

// ---- Redirections and pipes ----

struct redirection {
    char in[LINE_SIZE], out[LINE_SIZE];     // "" = not redirected
    int  append;                            // >> instead of >
};

// Take one command up to the next | from the line and remove the redirections.
// 1 = another one follows, 0 = last, -1 = syntax error
static int split(const char **line, char *cmd, struct redirection *r)
{
    const char *s = *line;
    int n = 0, quoted = 0, special = 0, more = 0;

    r->in[0] = r->out[0] = 0;
    r->append = 0;
    while (*s && !more) {
        if (*s == '"') quoted = !quoted;
        if (quoted || (*s != '<' && *s != '>' && *s != '|')) {
            cmd[n++] = *s++;
            continue;
        }
        special = 1;
        char c = *s++;
        if (c == '|') {
            more = 1;
            continue;
        }
        if (c == '>') {
            r->append = *s == '>';
            if (*s == '>') s++;
        }
        char *name = c == '<' ? r->in : r->out;
        int len = 0, name_quoted = 0;
        while (*s == ' ') s++;
        for (; *s && (name_quoted || (*s != ' ' && *s != '<' && *s != '>'
                                      && *s != '|')); s++) {
            if (*s == '"') name_quoted = !name_quoted;
            else           name[len++] = *s;
        }
        name[len] = 0;
        if (len == 0) return -1;
    }
    while (special && n > 0 && cmd[n - 1] == ' ') n--;  // "echo a > b"
    cmd[n] = 0;
    *line = s;
    return more;
}

// Create a temporary file for a pipe, returns its handle
static int64_t create_pipe(char *name)
{
    const char *dir = get_env("TEMP");
    copy(name, dir ? dir : "a:\\");
    int n = length(name);
    if (!is_separator(name[n - 1]) && name[n - 1] != ':') name[n++] = '\\';
    copy(name + n, "pipe0.$$$");
    for (; name[n + 4] <= '9'; name[n + 4]++)       // the first free one
        if ((int64_t)bdos_call(0x43, (uint64_t)name) < 0)
            return bdos_call2(0x3C, (uint64_t)name, FILE_HIDDEN);
    return ERR_TOO_MANY;
}

static int64_t open_output(const char *name, int append)
{
    if (append) {
        int64_t handle = bdos_call2(0x3D, (uint64_t)name, OPEN_WRITE);
        if (handle >= 0) bdos_call3(0x42, handle, 0, SEEK_FROM_END);
        if (handle != ERR_NOT_FOUND) return handle;
    }
    return bdos_call2(0x3C, (uint64_t)name, 0);
}

// Point handle 0 or 1 to file, returns the old assignment
static int64_t redirect(int64_t file, int nr)
{
    return file >= 0 ? (int64_t)bdos_call2(0x46, file, nr) : -1;
}

// back again and close the file
static int64_t restore(int64_t file, int nr, int64_t old)
{
    if (old >= 0) bdos_call2(0x46, old, nr);
    return file >= 0 ? (int64_t)bdos_call(0x3E, file) : 0;
}

// Run a command with its redirections. from and to are the files of the pipes
// before and after it, "" = none
static int run_redirected(const char *cmd, const struct redirection *r,
                          const char *from, const char *to, int64_t pipe)
{
    int64_t in = -1, file = pipe, error = 0;
    int end = 0;

    if (r->in[0]) from = r->in;             // < and > take precedence
    if (from[0]) {
        in = bdos_call2(0x3D, (uint64_t)from, OPEN_READ);
        if (in < 0) error = in;
    }
    if (error == 0 && r->out[0]) {
        if (to[0]) bdos_call(0x3E, pipe);   // the pipe stays empty
        file = open_output(r->out, r->append);
        if (file < 0) error = file;
    }
    if (error == 0) {
        int64_t old_in  = redirect(in, HANDLE_IN);
        int64_t old_out = redirect(file, HANDLE_OUT);
        end = execute(cmd);
        error = restore(file, HANDLE_OUT, old_out);
        restore(in, HANDLE_IN, old_in);
    } else {
        restore(file, HANDLE_OUT, -1);
        restore(in, HANDLE_IN, -1);
    }
    if (error != 0) out_error(error);
    return end;
}

// Run a line with redirections. As in DOS, "a | b" first writes the whole
// output of a to a file, which b then reads
static int run_line(const char *line)
{
    char cmd[LINE_SIZE];
    char pipes[2][LINE_SIZE + 16];          // one is read, one is filled
    struct redirection r;
    int more = 1, end = 0;

    // Redirections after if only apply if the condition is true
    const char *args = word(cmd, line);
    if (equal(cmd, "if")) return if_command(args);
    if (equal(cmd, "rem") || *cmd == ':') return 0;

    pipes[0][0] = pipes[1][0] = 0;
    for (int nr = 0; more && !end && !break_pressed(); nr++) {
        char *from = pipes[nr % 2], *to = pipes[(nr + 1) % 2];
        int64_t pipe = -1;

        to[0] = 0;
        more = split(&line, cmd, &r);
        const char *first = cmd;
        while (*first == ' ') first++;
        if (more < 0 || (*first == 0 && (more || nr > 0))) {
            out_line(_("Syntax error"));
            more = 0;
        } else if (more && (pipe = create_pipe(to)) < 0) {
            out_error(pipe);
            to[0] = 0;
            more = 0;
        } else {
            end = run_redirected(cmd, &r, from, to, pipe);
        }
        if (from[0]) bdos_call(0x41, (uint64_t)from);
        from[0] = 0;
    }
    for (int i = 0; i < 2; i++)             // after exit or Ctrl-C
        if (pipes[i][0]) bdos_call(0x41, (uint64_t)pipes[i]);
    return end;
}

// ---- Start ----

// Run the first autoexec.bat from C: on. Drive A: forgets changes, so its own one only
// counts if there is no other
static void start_autoexec(void)
{
    char name[] = "C:\\autoexec.bat", text[40];

    for (;;) {
        int64_t attr = bdos_call(0x43, (uint64_t)name);
        if (attr >= 0 && !(attr & FILE_DIR)) break;
        if (name[0] == 'A') return;
        name[0] = name[0] == 'Z' ? 'A' : name[0] + 1;
    }
    copy(text, "running ");
    copy(text + length(text), name);
    bdos_call2(0x12B, (uint64_t)"system", (uint64_t)text);
    start_batch(name, "autoexec", "");
}

// Is this the option /x at the beginning of the parameters?
static int option(const char *args, char letter)
{
    return args[0] == '/' && upper(args[1]) == letter && (args[2] == ' ' || args[2] == 0);
}

// exit in a COMMAND.COM that has to stay: only the batch files end
static void stay(void)
{
    if (batch_count > 0) {
        batch_count = 1;                // also all that wait because of call
        end_batch();
    } else {
        out_line(_("This is the first COMMAND.COM, there is nothing to go back to"));
    }
}

// Command interpreter: only knows the BDOS, not the BIOS. With /c it only runs the
// command that follows. With /p it stays forever and first runs autoexec.bat, but not
// with "/p /d"
uint64_t dos_main(const char *args, const char *own_env)
{
    uint8_t buf[2 + LINE_SIZE];
    char raw[LINE_SIZE], text[LINE_SIZE];

    bdos_call(0x33, BREAK_HANDLE);
    env = (char *)own_env;
    __environment = env;                // "set LANG=de" takes effect at once
    if (!get_env("PATH")) set_env("PATH", "A:\\DOS;A:\\DOS\\UNIX");
    if (!get_env("COMSPEC")) set_env("COMSPEC", "A:\\DOS\\COMMAND.COM");

    int permanent = option(args, 'P'), once = option(args, 'C');
    if (permanent) {
        const char *rest = args + 2;
        while (*rest == ' ') rest++;
        if (!option(rest, 'D')) start_autoexec();
    }
    if (once) {
        const char *line = args + 2;
        while (*line == ' ') line++;
        expand(text, line);
        if (run_line(text)) return result;
    }

    for (;;) {
        const char *line = text;

        if (once && batch_count == 0) return result;
        if (break_pressed()) {
            bdos_call(0x33, BREAK_CLEAR);
            if (batch_count > 0
                && ask(_("Cancel batch file (Y/N)? ")) == 'y') {
                batch_count = 1;        // also all that wait because of call
                end_batch();
            }
            continue;
        }
        if (batch_count > 0) {
            if (!batch_line(raw)) {
                end_batch();
                continue;
            }
            line = raw;
            while (*line == ' ') line++;
            if (*line == ':') continue;     // label
            int show = echo_on && *line != '@' && *line != 0;
            if (*line == '@') line++;       // do not show this line
            expand(text, line);
            line = text;
            if (show) {
                prompt();
                out(line);
                out("\r\n");
            }
        } else {
            normal_color();             // in case a program left colors behind
            if (echo_on) prompt();
            buf[0] = LINE_SIZE;
            if ((int64_t)bdos_call(0x0A, (uint64_t)buf) == ERR_END)
                return 0;               // "command < file" is done
            line = (const char *)&buf[2];
        }
        if (run_line(line)) {
            if (!permanent) return 0;
            stay();
        }
    }
}
