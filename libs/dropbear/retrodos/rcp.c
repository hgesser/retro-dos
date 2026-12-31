// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// rcp.c: the protocol of scp before OpenSSH 9, also of the one in Retro-DOS. The other
// side starts "scp -t directory" here to send something, or "scp -f file" to get it. A line
// tells what comes: C = file, D = directory, E = its end, T = time for the next one. The
// other side answers each of them, and also each file, with 0 or with 1 and a message

#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "names.h"
#include "transfer.h"

#define LINE  (NAME_SIZE + 64)
#define DEPTH 32                            // directories in directories

struct rcp {
    int  receive, recursive, times, directory;      // options
    char *names, *next;                     // what the command names, each ends with 0
    enum { LINES, BODY, AFTER_BODY,         // receive
           ANSWER, SEND } state;
    char line[LINE];
    size_t size;                            // of this line
    int  errors;

    char dos[PATH_SIZE];                    // this file or directory
    size_t lengths[DEPTH];                  // of the paths of the directories around it
    int  depth;
    size_t length;                          // of dos without the name of this file
    int  file;                              // -1 = none
    uint64_t position, end;
    int  failed;                            // ERR_... when writing
    int  timed;                             // the next one gets this time
    time_t time;

    struct ffblk found[DEPTH + 1];          // the first one is for patterns
    int  more[DEPTH + 1];
    enum { NEXT, TIME_SENT, HEAD_SENT } step;       // before the answer
    struct properties p;
    int  pattern;                           // found[0] has more names
};

// ---- Command ----

// One word, as a shell on Unix would see it. Only a backslash in front of a letter stays,
// somebody could mean d:\dir
static char *read_word(char *to, const char **from)
{
    const char *s = *from + strspn(*from, " \t");
    char quote = 0, *start = to;
    if (!*s) return 0;
    for (; *s && (quote || !strchr(" \t", *s)); s++) {
        if (quote ? *s == quote : *s == '\'' || *s == '"') quote = quote ? 0 : *s;
        else if (*s == '\\' && s[1] && quote != '\''
                 && strchr(" \t'\"\\*?[]()&;|<>$`!#~{}", s[1])) *to++ = *++s;
        else *to++ = *s;
    }
    *to++ = 0;
    *from = s;
    return start;
}

static int read_command(struct rcp *r, const char *command)
{
    char *to = r->names, *word = read_word(to, &command);
    int from = 0, options = 1;
    if (!word || strcmp(word, "scp") != 0) return 0;
    while ((word = read_word(to, &command))) {
        if (options && strcmp(word, "--") == 0) {
            options = 0;
        } else if (options && word[0] == '-' && word[1]) {
            for (char *s = word + 1; *s; s++) {
                if      (*s == 't') r->receive = 1;
                else if (*s == 'f') from = 1;
                else if (*s == 'r') r->recursive = 1;
                else if (*s == 'p') r->times = 1;
                else if (*s == 'd') r->directory = 1;
                else if (!strchr("vqT", *s)) return 0;
            }
        } else {
            options = 0;
            if (!*word) strcpy(word, ".");
            to += strlen(word) + 1;
        }
    }
    *to = 0;                                // the list ends with an empty name
    return from != r->receive && to != r->names;
}

// ---- Both directions ----

static void answer_ok(struct transfer *t)
{
    transfer_put(t, "", 1);
}

static void answer_error(struct transfer *t, const char *name, int error)
{
    struct rcp *r = t->data;
    char text[200], line[NAME_SIZE + 300];
    if (error) error_text(text, sizeof text, error);
    else       name_utf8(text, sizeof text, _("is a directory, only -r copies it"));
    snprintf(line, sizeof line, "\1scp: %s: %s\n", name, text);
    transfer_put(t, line, strlen(line));
    r->errors++;
}

static void tell_error(struct transfer *t, int error)
{
    struct rcp *r = t->data;
    char name[NAME_SIZE];
    name_from_dos(name, r->dos);
    answer_error(t, name, error);
}

static void give_up(struct transfer *t, const char *why)
{
    char line[200] = "\2scp: ";
    name_utf8(line + 6, sizeof line - 7, why);
    strcat(line, "\n");
    transfer_put(t, line, strlen(line));
    transfer_end(t, 1);
}

static int add_name(struct rcp *r, const char *name)
{
    size_t n = strlen(r->dos);
    if (n + strlen(name) + 2 > sizeof r->dos) return 0;
    if (r->dos[n - 1] != '\\') r->dos[n++] = '\\';
    strcpy(r->dos + n, name);
    return 1;
}

static void close_file(struct rcp *r, int *error)
{
    int result = r->file >= 0 ? file_shut(r->file) : 0;
    r->file = -1;
    if (error && *error == 0) *error = result;
}

// A line up to \n. 1 = it is complete
static int collect_line(struct transfer *t)
{
    struct rcp *r = t->data;
    while (t->in_start < t->in_end) {
        char c = t->in[t->in_start++];
        if (c == '\n') {
            r->line[r->size] = 0;
            r->size = 0;
            return 1;
        }
        if (r->size == sizeof r->line - 1 || !c) {
            give_up(t, _("the other side does not follow the protocol"));
            return 0;
        }
        r->line[r->size++] = c;
    }
    return 0;
}

// ---- Receive ----

// "0644 1234 name"
static int read_head(const char *line, uint64_t *size, char *dos)
{
    char *end, full[PATH_SIZE], path[NAME_SIZE + 8];
    strtoul(line, &end, 8);
    if (*end++ != ' ' || *end < '0' || *end > '9') return 0;
    *size = strtoull(end, &end, 10);
    if (*end++ != ' ' || !*end || strchr(end, '/') || strlen(end) >= NAME_SIZE
        || strcmp(end, ".") == 0 || strcmp(end, "..") == 0) return 0;
    // The same checks as for a whole path
    snprintf(path, sizeof path, "/a:/%s", end);
    if (name_to_dos(full, path, 0) != NAME_OK) return 0;
    strcpy(dos, full + 3);
    return 1;
}

static int is_directory(const char *dos)
{
    struct properties p;
    return properties_get(dos, &p) == 0 && p.directory;
}

static void take_line(struct transfer *t)
{
    struct rcp *r = t->data;
    char name[PATH_SIZE], kind = r->line[0];
    uint64_t size;
    long long time;
    if (kind == 1 || kind == 2) {           // it could not read something
        r->errors++;
        if (kind == 2) transfer_end(t, 1);
        return;
    }
    if (kind == 'T' && sscanf(r->line + 1, "%lld", &time) == 1) {
        r->time = time;
        r->timed = 1;
        return answer_ok(t);
    }
    if (kind == 'E' && r->depth > 0) {
        r->dos[r->lengths[--r->depth]] = 0;
        return answer_ok(t);
    }
    if ((kind != 'C' && kind != 'D') || !read_head(r->line + 1, &size, name)
        || (kind == 'D' && (!r->recursive || r->depth == DEPTH)))
        return give_up(t, _("the other side does not follow the protocol"));

    size_t length = strlen(r->dos);
    int result = 0, timed = r->timed;
    r->timed = 0;
    // The first one can get the name from the command
    if ((r->depth > 0 || is_directory(r->dos)) && !add_name(r, name)) {
        r->dos[length] = 0;
        return tell_error(t, ERR_PATH);
    }
    if (kind == 'D') {
        if (!is_directory(r->dos)) result = (int)bdos_call(0x39, (uint64_t)r->dos);
        if (result == 0) {
            r->lengths[r->depth++] = length;
            return answer_ok(t);
        }
    } else {
        r->file = result = file_open_new(r->dos);
        if (result >= 0) {
            r->position = 0;
            r->end = size;
            r->failed = 0;
            r->timed = timed;
            r->state = BODY;
            r->length = length;
            return answer_ok(t);
        }
    }
    tell_error(t, result);
    r->dos[length] = 0;
}

static int receive(struct transfer *t)
{
    struct rcp *r = t->data;
    size_t n = t->in_end - t->in_start;
    if (transfer_room(t) < 2 * NAME_SIZE) return 0;
    if (r->state != AFTER_BODY && n == 0 && !(r->state == BODY && r->end == r->position)) {
        if (t->ended) transfer_end(t, r->errors || r->state != LINES || r->depth);
        return t->ended;
    }
    if (r->state == LINES) {
        if (collect_line(t)) take_line(t);
        return 1;
    }
    if (r->state == BODY) {
        if (n > r->end - r->position) n = r->end - r->position;
        if (n > TRANSFER_BLOCK) n = TRANSFER_BLOCK;
        // After an error the rest still arrives
        if (n && r->failed == 0) {
            int64_t result = file_put(r->file, r->position, t->in + t->in_start, n);
            if (result < 0) r->failed = (int)result;
        }
        t->in_start += n;
        r->position += n;
        if (r->position == r->end) r->state = AFTER_BODY;
        return 1;
    }
    // The other side tells whether it could read everything
    if (n == 0) {
        if (t->ended) transfer_end(t, 1);
        return t->ended;
    }
    if (t->in[t->in_start] == 0) t->in_start++;     // otherwise a line with the error comes
    if (r->timed && r->failed == 0) file_time(r->file, r->time);
    close_file(r, &r->failed);
    if (r->failed) tell_error(t, r->failed);
    else           answer_ok(t);
    r->dos[r->length] = 0;
    r->timed = 0;
    r->state = LINES;
    return 1;
}

// ---- Send ----

static const char *last_part(const char *dos)
{
    const char *s = strrchr(dos, '\\');
    return s ? s + 1 : dos;
}

static void send_head(struct transfer *t)
{
    struct rcp *r = t->data;
    char line[LINE], name[NAME_SIZE];
    name_utf8(name, sizeof name, last_part(r->dos));
    if (!*name) snprintf(name, sizeof name, "%c", r->dos[0]);       // a whole drive
    snprintf(line, sizeof line, "%c%s %lld %s\n", r->p.directory ? 'D' : 'C',
             r->p.directory ? "0755" : r->p.readonly ? "0444" : "0644",
             (long long)r->p.size, name);
    transfer_put(t, line, strlen(line));
    r->step = HEAD_SENT;
    r->state = ANSWER;
}

static void send_this(struct transfer *t)
{
    struct rcp *r = t->data;
    char line[64];
    int result = properties_get(r->dos, &r->p);
    r->step = NEXT;
    r->state = SEND;
    if (result != 0) return tell_error(t, result);
    if (r->p.directory && !r->recursive) return tell_error(t, 0);
    if (r->p.directory && r->depth == DEPTH) return tell_error(t, ERR_PATH);
    if (!r->p.directory) {
        r->file = result = file_open_read(r->dos);
        if (result < 0) return tell_error(t, result);
    }
    if (!r->times) return send_head(t);
    snprintf(line, sizeof line, "T%lld 0 %lld 0\n", (long long)r->p.time, (long long)r->p.time);
    transfer_put(t, line, strlen(line));
    r->step = TIME_SENT;
    r->state = ANSWER;
}

// Find what comes next. The path of the last one is still in dos
static void send_next(struct transfer *t)
{
    struct rcp *r = t->data;
    if (r->depth > 0) {
        struct ffblk *f = &r->found[r->depth];
        r->dos[r->lengths[r->depth - 1]] = 0;
        while (r->more[r->depth]) {
            char name[256];
            strcpy(name, f->ff_name);
            r->more[r->depth] = findnext(f) == 0;
            if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
            if (add_name(r, name)) return send_this(t);
            return tell_error(t, ERR_PATH);
        }
        r->depth--;
        transfer_put(t, "E\n", 2);
        r->state = ANSWER;
        return;
    }
    while (r->pattern && r->more[0]) {
        char name[256];
        strcpy(name, r->found[0].ff_name);
        r->more[0] = findnext(&r->found[0]) == 0;
        *strrchr(r->dos, '\\') = 0;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
        if (add_name(r, name)) return send_this(t);
        return tell_error(t, ERR_PATH);
    }
    r->pattern = 0;
    if (!*r->next) return transfer_end(t, r->errors != 0);
    const char *name = r->next;
    r->next += strlen(r->next) + 1;
    if (name_to_dos(r->dos, name, NAME_PATTERN) != NAME_OK) return answer_error(t, name, ERR_NOT_FOUND);
    if (!strpbrk(last_part(r->dos), "*?")) return send_this(t);
    r->more[0] = findfirst(r->dos, &r->found[0], r->recursive ? FA_DIREC : 0) == 0;
    r->pattern = r->more[0];
    if (!r->pattern) answer_error(t, name, ERR_NOT_FOUND);
}

static void open_directory(struct rcp *r)
{
    char pattern[PATH_SIZE + 4];
    size_t n = strlen(r->dos);
    r->lengths[r->depth++] = n;
    snprintf(pattern, sizeof pattern, "%s%s*", r->dos, r->dos[n - 1] == '\\' ? "" : "\\");
    r->more[r->depth] = findfirst(pattern, &r->found[r->depth], FA_DIREC | FA_HIDDEN) == 0;
}

// The other side agrees with what we have sent
static void go_on(struct transfer *t)
{
    struct rcp *r = t->data;
    int step = r->step;
    r->step = NEXT;
    r->state = SEND;
    if (step == TIME_SENT) return send_head(t);
    if (step == HEAD_SENT && r->p.directory) return open_directory(r);
    r->position = 0;
    r->end = r->file >= 0 ? r->p.size : 0;
}

static void send_block(struct transfer *t)
{
    struct rcp *r = t->data;
    static char block[TRANSFER_BLOCK];
    size_t n = sizeof block;
    if (n > r->end - r->position) n = r->end - r->position;
    if (n > 0) {
        // The size is a promise, so after an error there is something else
        int64_t result = r->failed ? 0 : file_get(r->file, r->position, block, n);
        if (result < (int64_t)n) {
            r->failed = result < 0 ? (int)result : ERR_NOT_FOUND;
            memset(block, 0, n);
        }
        transfer_put(t, block, n);
        r->position += n;
        return;
    }
    close_file(r, 0);
    if (r->failed) tell_error(t, r->failed);
    else           answer_ok(t);
    r->failed = 0;
    r->state = ANSWER;
}

static int send(struct transfer *t)
{
    struct rcp *r = t->data;
    if (transfer_room(t) < TRANSFER_BLOCK + 2 * NAME_SIZE) return 0;
    if (r->state == SEND) {
        if (r->file >= 0 && t->ended && t->in_start == t->in_end) transfer_end(t, 1);
        else if (r->file >= 0) send_block(t);
        else              send_next(t);
        return 1;
    }
    if (t->in_start == t->in_end) {
        if (t->ended) transfer_end(t, 1);
        return t->ended;
    }
    if (r->size == 0 && t->in[t->in_start] == 0) {
        t->in_start++;
        go_on(t);
        return 1;
    }
    if (!collect_line(t)) return 1;
    r->errors++;
    if (r->line[0] != 1) {
        transfer_end(t, 1);
        return 1;
    }
    close_file(r, 0);                       // it does not want this one
    r->step = NEXT;
    r->state = SEND;
    return 1;
}

// ---- Start and end ----

static void stop(struct transfer *t)
{
    struct rcp *r = t->data;
    close_file(r, 0);
    free(r->names);
    r->names = 0;
}

int rcp_start(struct transfer *t, const char *command)
{
    struct rcp *r = calloc(1, sizeof *r);
    if (!r) return 0;
    r->names = r->next = malloc(2 * strlen(command) + 4);
    r->file = -1;
    if (!r->names || !read_command(r, command)) {
        free(r->names);
        free(r);
        return 0;
    }
    t->data = r;
    t->work = r->receive ? receive : send;
    t->stop = stop;
    r->state = r->receive ? LINES : ANSWER; // it starts with a 0
    if (!r->receive) return 1;
    if (name_to_dos(r->dos, r->names, 0) != NAME_OK
        || (r->directory && !is_directory(r->dos))) {
        answer_error(t, r->names, ERR_PATH);
        transfer_end(t, 1);
    } else {
        answer_ok(t);
    }
    return 1;
}
