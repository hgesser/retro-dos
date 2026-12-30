// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// complete.c: complete names of files and directories

#include "complete.h"
#include "path.h"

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

// Is there a command at text[i] that only takes directories?
static int wants_dir(const char *text, int i, int end)
{
    static const char *const commands[] = { "cd", "chdir", "rd", "rmdir" };
    char w[8];
    int n = 0;
    while (i < end && text[i] == ' ') i++;
    while (i < end && text[i] != ' ' && n < 7) w[n++] = text[i++];
    w[n] = 0;
    if (i == end) return 0;             // this is still the command itself
    for (unsigned k = 0; k < sizeof commands / sizeof *commands; k++)
        if (same_name(w, commands[k])) return 1;
    return 0;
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
    c->only_dirs = wants_dir(text, command, c->start);

    int n = 0;
    for (int i = c->start; i < cursor && n < WORD_SIZE - 2; i++)
        if (text[i] != '"') c->word[n++] = text[i];
    c->word[n] = 0;
    c->name[0] = 0;
}

int complete_next(struct completion *c, int direction, char *out, int size)
{
    struct location l;
    struct dir_pos p;
    struct fat_entry f;
    const char *last;
    if (c->word[0] == '/') return -1;           // switches such as /w
    if (path_walk(c->word, &l, &last) != 0) return -1;

    char pattern[WORD_SIZE];
    int n = 0;
    while (last[n]) {
        pattern[n] = last[n];
        n++;
    }
    pattern[n++] = '*';
    pattern[n]   = 0;

    // The directory is not sorted. We want the next name after the last one,
    // and if there is none, the very first
    char next[WORD_SIZE], first[WORD_SIZE];
    next[0] = first[0] = 0;
    fat_first(l.dir, &p);
    while (fat_next(l.volume, &p, &f)) {
        if (f.attr & (ATTR_LABEL | ATTR_HIDDEN)) continue;
        if (c->only_dirs && !(f.attr & ATTR_DIR)) continue;
        if (same_name(f.name, ".") || same_name(f.name, "..")) continue;
        if (!match_name(pattern, f.name)) continue;

        if (!first[0] || compare(f.name, first) * direction < 0)
            copy(first, f.name);
        if (c->name[0] && compare(f.name, c->name) * direction > 0
            && (!next[0] || compare(f.name, next) * direction < 0))
            copy(next, f.name);
    }
    const char *found = next[0] ? next : first;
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
