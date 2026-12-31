// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// complete.c: complete names of files, programs and manual pages
//
// The first word of a command is a program, from the current directory or from PATH.
// After "man" comes the name of a page. Everything else is a file or directory

#include "bdos.h"
#include "complete.h"
#include "path.h"

#define PAGES "a:\\dos\\man\\"      // see tools/man/man.c

static int lower(char c)
{
    return c >= 'A' && c <= 'Z' ? c + 'a' - 'A' : (uint8_t)c;
}

static int compare(const char *a, const char *b)
{
    while (*a && lower(*a) == lower(*b)) {
        a++;
        b++;
    }
    return lower(*a) - lower(*b);
}

static void copy(char *to, const char *from)
{
    while ((*to++ = *from++))
        ;
}

// What belongs in the word at text[end] if the command begins at text[i]?
static int kind_of(const char *text, int i, int end)
{
    static const char *const commands[] = { "cd", "chdir", "rd", "rmdir" };
    char w[8];
    int n = 0;
    while (i < end && text[i] == ' ') i++;
    if (i == end) return COMPLETE_PROGRAM;
    while (i < end && text[i] != ' ' && n < 7) w[n++] = text[i++];
    w[n] = 0;
    for (unsigned k = 0; k < sizeof commands / sizeof *commands; k++)
        if (same_name(w, commands[k])) return COMPLETE_DIR;
    while (i < end && text[i] == ' ') i++;
    return i == end && same_name(w, "man") ? COMPLETE_PAGE : COMPLETE_FILE;
}

void complete_begin(struct completion *c, const char *text, int cursor)
{
    int quoted = 0, command = 0;
    c->start = 0;
    for (int i = 0; i < cursor; i++) {
        if (text[i] == '"') quoted = !quoted;
        if (quoted) continue;
        if (text[i] == '|') command = i + 1;
        if (text[i] == ' ' || text[i] == '<' || text[i] == '>'
            || text[i] == '|')
            c->start = i + 1;
    }
    c->kind = kind_of(text, command, c->start);

    int n = 0;
    for (int i = c->start; i < cursor && n < WORD_SIZE - 2; i++)
        if (text[i] != '"') c->word[n++] = text[i];
    c->word[n] = 0;
    c->name[0] = 0;
}

// ---- Searching ----

struct search {
    const struct completion *c;
    int  kind;
    int  direction;
    char pattern[WORD_SIZE];
    // The directories are not sorted. We want the next name after the last one, and if
    // there is none, the very first
    char next[WORD_SIZE], first[WORD_SIZE];
};

static void consider(struct search *s, const char *name)
{
    const char *last = s->c->name;
    if (!match_name(s->pattern, name)) return;
    if (!s->first[0] || compare(name, s->first) * s->direction < 0)
        copy(s->first, name);
    if (last[0] && compare(name, last) * s->direction > 0
        && (!s->next[0] || compare(name, s->next) * s->direction < 0))
        copy(s->next, name);
}

// Cut the extension off if it is one of these, 0 = it is another one
static int cut_extension(char *name, const char *const *endings)
{
    char *dot = 0;
    for (; *name; name++) if (*name == '.') dot = name;
    for (; dot && *endings; endings++)
        if (same_name(dot, *endings)) {
            *dot = 0;
            return 1;
        }
    return 0;
}

static void search_directory(struct search *s, const struct location *l, int dirs)
{
    static const char *const programs[] = { ".com", ".exe", ".bat", 0 };
    static const char *const pages[]    = { ".txt", 0 };
    struct dir_pos p;
    struct fat_entry f;
    char name[WORD_SIZE];
    int typed_extension = 0;
    for (const char *w = s->c->word; *w; w++) if (*w == '.') typed_extension = 1;

    fat_first(l->dir, &p);
    while (fat_next(l->volume, &p, &f)) {
        int is_dir = (f.attr & ATTR_DIR) != 0;
        if (f.attr & (ATTR_LABEL | ATTR_HIDDEN)) continue;
        if (is_dir ? !dirs : s->kind == COMPLETE_DIR) continue;
        if (same_name(f.name, ".") || same_name(f.name, "..")) continue;
        copy(name, f.name);
        if (!is_dir && s->kind == COMPLETE_PROGRAM) {
            if (!cut_extension(name, programs)) continue;
            if (typed_extension) copy(name, f.name);
        }
        if (s->kind == COMPLETE_PAGE
            && (!cut_extension(name, pages) || same_name(name, "index"))) continue;
        consider(s, name);
    }
}

// The same with the path of a directory. Without \ at the end it is added
static void search_path(struct search *s, const char *path, int length)
{
    char dir[PATH_SIZE];
    struct location l;
    const char *last;
    if (length == 0 || length > PATH_SIZE - 2) return;
    for (int i = 0; i < length; i++) dir[i] = path[i];
    char end = dir[length - 1];
    if (end != '\\' && end != '/' && end != ':') dir[length++] = '\\';
    dir[length] = 0;
    if (path_walk(dir, &l, &last) == 0) search_directory(s, &l, 0);
}

// Value of an environment variable, "" = does not exist
static const char *variable(const char *name)
{
    const char *p = exec_environment();
    while (p && *p) {
        int i = 0;
        while (name[i] && p[i] == name[i]) i++;
        if (!name[i] && p[i] == '=') return p + i + 1;
        while (*p++)
            ;
    }
    return "";
}

static void search_programs(struct search *s)
{
    for (const char *p = variable("PATH"); *p; ) {
        int n = 0;
        while (p[n] && p[n] != ';') n++;
        search_path(s, p, n);
        p += n;
        if (*p) p++;
    }
}

// Like man: pages in the language of LANG, "de_DE.UTF-8" -> "de", and English ones
static void search_pages(struct search *s)
{
    char path[sizeof PAGES + 8] = PAGES;
    const int start = sizeof PAGES - 1;
    const char *lang = variable("LANG");
    int n = 0;
    for (; n < 8 && lower(lang[n]) >= 'a' && lower(lang[n]) <= 'z'; n++)
        path[start + n] = lang[n];
    if (n > 0) search_path(s, path, start + n);
    path[start]     = 'e';
    path[start + 1] = 'n';
    search_path(s, path, start + 2);
}

int complete_next(struct completion *c, int direction, char *out, int size)
{
    static struct search s;
    struct location l;
    const char *last;
    if (c->word[0] == '/') return -1;           // switches such as /w
    if (path_walk(c->word, &l, &last) != 0) return -1;

    int n = 0;
    while (last[n]) {
        s.pattern[n] = last[n];
        n++;
    }
    s.pattern[n++] = '*';
    s.pattern[n]   = 0;
    s.c         = c;
    s.kind      = c->kind;
    s.direction = direction;
    s.next[0]   = s.first[0] = 0;

    // With a path in front it is only about that directory
    if (last != c->word && s.kind != COMPLETE_DIR) s.kind = COMPLETE_FILE;
    if (s.kind == COMPLETE_PAGE) {
        search_pages(&s);
    } else {
        search_directory(&s, &l, 1);
        if (s.kind == COMPLETE_PROGRAM) search_programs(&s);
    }
    // No program, then any file will do
    if (!s.first[0] && s.kind == COMPLETE_PROGRAM) {
        s.kind = COMPLETE_FILE;
        search_directory(&s, &l, 1);
    }
    const char *found = s.next[0] ? s.next : s.first;
    if (!found[0]) return -1;

    // the path in front stays as it was typed
    int before = last - c->word, length = 0, quote = 0;
    for (int i = 0; i < before; i++) if (c->word[i] == ' ') quote = 1;
    for (; found[length]; length++)  if (found[length] == ' ') quote = 1;
    if (before + length + 2 * quote >= size) return -1;

    copy(c->name, found);
    if (quote) *out++ = '"';
    for (int i = 0; i < before; i++) *out++ = c->word[i];
    for (int i = 0; i < length; i++) *out++ = found[i];
    if (quote) *out++ = '"';
    *out = 0;
    return 0;
}
