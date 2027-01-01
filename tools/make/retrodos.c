// Retro-DOS. Like pdpmake this file is in the public domain
// retrodos.c: runs the commands of a makefile. Programs are started directly, so a command
// can be as long as necessary. COMMAND.COM only gets what it alone can do. A few commands
// of Unix are here, so that the same makefile works on Retro-DOS and on the Mac

#include "make.h"
#include <bdos.h>
#include <dir.h>
#include <glob.h>
#include <nls.h>                        // __environment
#include <process.h>

#define SHELL_MAX 250                   // longest line of COMMAND.COM

char **environ;

static char start_directory[PATH_SIZE + 4];

// ---- Small things ----

char *last_separator(const char *path)
{
    const char *last = 0;
    for (; *path; path++)
        if (*path == '/' || *path == '\\') last = path;
    return (char *)last;
}

// The current directory belongs to all programs together, also the one that started us
static void go_to(const char *path)
{
    if (path[0] && path[1] == ':') setdisk(toupper(path[0]) - 'A');
    chdir(path);
}

static void go_back(void) { go_to(start_directory); }

void retrodos_start(void)
{
    int count = 0;
    for (const char *s = __environment; *s; s += strlen(s) + 1) count++;
    environ = xmalloc((count + 1) * sizeof *environ);
    count = 0;
    for (const char *s = __environment; *s; s += strlen(s) + 1) environ[count++] = xstrdup(s);
    environ[count] = 0;
    getcwd(start_directory, sizeof start_directory);
    atexit(go_back);
    bdos_call(0x33, BREAK_HANDLE);      // see stop_after_break()
}

// Ctrl-C ends the command. A half-written target must not look finished the next time. The
// key stays pressed, so the program that started us also notices it
static void stop_after_break(const char *directory)
{
    if (!bdos_call(0x33, BREAK_QUERY)) return;
    go_to(directory);                   // the command may have changed it
    remove_target();
    exit(EXIT_BREAK);
}

int retrodos_touch(const char *name)
{
    time_t now = time(0);
    struct tm *t = localtime(&now);
    int handle = open(name, O_RDWR | O_CREAT, 0666);
    if (handle < 0) return -1;
    int error = (int)bdos_call3(0x57, handle,
                                (t->tm_year - 80) << 9 | (t->tm_mon + 1) << 5 | t->tm_mday,
                                t->tm_hour << 11 | t->tm_min << 5 | t->tm_sec / 2);
    close(handle);
    return error;
}

// The Pi has no clock of its own. Without a network the date has to be typed in, and with a
// wrong one everything would be built again and again
void retrodos_check_clock(const char *name, time_t t)
{
    static int told = 0;
    if (told || t <= time(0) + 2) return;
    told = 1;
    warning("%s is from the future. Is the clock right? See \"date\"", name);
}

// ---- Commands that are built in ----

static int complain(const char *command, const char *name)
{
    fprintf(stderr, "%s: %s: %s\n", command, name, strerror(errno));
    return 1;
}

static int copy_file(const char *from, const char *to)
{
    static char buf[65536];
    ssize_t n = 0;
    int in = open(from, O_RDONLY | O_BINARY);
    if (in < 0) return complain("cp", from);
    int out = open(to, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666);
    if (out < 0) {
        complain("cp", to);
        close(in);
        return 1;
    }
    while ((n = read(in, buf, sizeof buf)) > 0)
        if (write(out, buf, n) != n) {
            n = -1;
            break;
        }
    if (n < 0) complain("cp", to);
    close(in);
    if (close(out) != 0) n = -1;
    return n < 0;
}

static int is_directory(const char *path)
{
    struct stat s;
    return stat(path, &s) == 0 && S_ISDIR(s.st_mode);
}

static int copy_or_move(const char *command, int count, char **names)
{
    int error = 0, move = command[0] == 'm';
    if (count < 2) {
        fprintf(stderr, "%s: file name missing\n", command);
        return 1;
    }
    const char *to = names[--count];
    int directory = is_directory(to);
    if (count > 1 && !directory) {
        errno = ENOTDIR;
        return complain(command, to);
    }
    for (int i = 0; i < count; i++) {
        char *name = last_separator(names[i]), *target;
        target = directory ? xconcat3(to, "/", name ? name + 1 : names[i]) : xstrdup(to);
        if (stricmp(names[i], target) == 0) {
            fprintf(stderr, "%s: %s is the same file\n", command, target);
            error = 1;
        } else {
            if (move) remove(target);
            if (!move || rename(names[i], target) != 0) {       // maybe another drive
                int failed = copy_file(names[i], target);
                if (move && !failed) failed = remove(names[i]) != 0;
                error |= failed;
            }
        }
        free(target);
    }
    return error;
}

static int make_directory(char *path, int parents)
{
    if (parents) {
        for (char *s = path; *s; s++) {
            if ((*s != '/' && *s != '\\') || s == path || s[-1] == ':') continue;
            char c = *s;
            *s = 0;
            if (!is_directory(path)) mkdir(path);
            *s = c;
        }
        if (is_directory(path)) return 0;
    }
    return mkdir(path) == 0 ? 0 : complain("mkdir", path);
}

// Returns -1 if name is none of these commands. words are its parameters
static int built_in(const char *name, int count, char **words)
{
    int error = 0, first = 0, force = 0, parents = 0;

    if (strcmp(name, "true") == 0 || strcmp(name, ":") == 0) return 0;
    if (strcmp(name, "echo") == 0) {
        for (int i = 0; i < count; i++) printf("%s%s", i ? " " : "", words[i]);
        putchar('\n');
        return 0;
    }
    if (strcmp(name, "cd") == 0) {
        if (count != 1) return -1;
        if (!is_directory(words[0])) {
            errno = ENOENT;
            return complain("cd", words[0]);
        }
        go_to(words[0]);
        return 0;
    }
    if (strcmp(name, "rm") && strcmp(name, "cp") && strcmp(name, "mv") && strcmp(name, "mkdir"))
        return -1;

    for (; first < count && words[first][0] == '-'; first++)
        for (const char *s = words[first] + 1; *s; s++) {
            if      (*s == 'f') force = 1;
            else if (*s == 'p') parents = 1;
            else {
                fprintf(stderr, "%s: option -%c is not available\n", name, *s);
                return 1;
            }
        }
    words += first;
    count -= first;
    if (strcmp(name, "mkdir") == 0) {
        for (int i = 0; i < count; i++) error |= make_directory(words[i], parents);
        return error;
    }

    // Wildcards
    glob_t g = { 0 };
    for (int i = 0; i < count; i++)
        glob(words[i], GLOB_NOCHECK | (i ? GLOB_APPEND : 0), 0, &g);
    if (strcmp(name, "rm") == 0) {
        for (size_t i = 0; i < g.gl_pathc; i++)
            if (remove(g.gl_pathv[i]) != 0 && !(force && errno == ENOENT))
                error |= complain("rm", g.gl_pathv[i]);
    } else {
        error = copy_or_move(name, g.gl_pathc, g.gl_pathv);
    }
    globfree(&g);
    return error;
}

// ---- Programs ----

static int is_file(const char *path)
{
    struct stat s;
    return stat(path, &s) == 0 && S_ISREG(s.st_mode);
}

// Finds name, name.com and name.exe in dir
static char *try_program(const char *dir, const char *name)
{
    static const char *const endings[] = { "", ".com", ".exe" };
    const char *last = last_separator(name);
    const char *dot = strrchr(last ? last : name, '.');
    size_t n = strlen(dir);
    const char *between = n == 0 || strchr("\\/:", dir[n - 1]) ? "" : "\\";
    char *start = xconcat3(dir, between, name);
    for (int i = 0; i < 3; i++) {
        if (i == 0 && !(dot && (stricmp(dot, ".com") == 0 || stricmp(dot, ".exe") == 0)))
            continue;
        char *path = xconcat3(start, endings[i], "");
        if (is_file(path)) {
            free(start);
            return path;
        }
        free(path);
    }
    free(start);
    return 0;
}

static char *find_program(const char *name)
{
    char *found = try_program("", name);
    if (found || last_separator(name) || strchr(name, ':')) return found;
    const char *list = getenv("PATH");
    if (!list) return 0;
    char *copy = xstrdup(list), *rest = copy, *dir;
    while (!found && (dir = strsep(&rest, ";")))
        if (*dir) found = try_program(dir, name);
    free(copy);
    return found;
}

// Splits s into words and removes the quotation marks
static int split(char *s, char **words)
{
    int count = 0;
    for (;;) {
        while (isblank((unsigned char)*s)) s++;
        if (*s == 0) return count;
        char *to = s, quote = 0;
        words[count++] = to;
        for (; *s && (quote || !isblank((unsigned char)*s)); s++) {
            if      (quote ? *s == quote : *s == '"' || *s == '\'') quote = quote ? 0 : *s;
            else    *to++ = *s;
        }
        if (*s) s++;
        *to = 0;
    }
}

static int run(const char *command)
{
    int special = 0, status;
    while (isblank((unsigned char)*command)) command++;
    if (*command == 0) return 0;
    for (const char *s = command, *quote = 0; *s; s++) {
        if (*s == '"') quote = quote ? 0 : s;
        if (*s == '%' || (!quote && strchr("<>|", *s))) special = 1;
    }

    char *copy = xstrdup(command);
    char **words = xmalloc((strlen(command) / 2 + 2) * sizeof *words);
    int count = split(copy, words);
    status = special ? -1 : built_in(words[0], count - 1, words + 1);
    fflush(0);
    char *program = status < 0 && !special ? find_program(words[0]) : 0;
    if (program) {
        // The parameters as they were written, together with their quotation marks
        const char *s = command;
        int quoted = 0;
        for (; *s && (quoted || !isblank((unsigned char)*s)); s++)
            if (*s == '"') quoted = !quoted;
        while (isblank((unsigned char)*s)) s++;
        int64_t error = run_program(program, s, 0);
        status = error == 0 ? (int)(bdos_call(0x4D, 0) & 0xFF) : 126;
        if (error) fprintf(stderr, "%s: cannot be started\n", program);
        free(program);
    } else if (status < 0) {
        if (strlen(command) > SHELL_MAX) {
            fprintf(stderr, "Too long for COMMAND.COM: %.60s...\n", command);
            status = 1;
        } else {
            status = system(command) & 0xFF;
        }
    }
    free(words);
    free(copy);
    return status;
}

// "a && b" runs b only if a worked. Afterwards we are in the same directory as before
int retrodos_system(const char *command)
{
    char before[PATH_SIZE + 4];
    char *copy = xstrdup(command), *s = copy, *next;
    int status = 0, quoted = 0;

    if (!getcwd(before, sizeof before)) before[0] = 0;
    for (; s && status == 0; s = next) {
        next = 0;
        for (char *p = s; *p; p++) {
            if (*p == '"') quoted = !quoted;
            if (quoted || p[0] != '&' || p[1] != '&') continue;
            *p = 0;
            next = p + 2;
            break;
        }
        status = run(s);
        stop_after_break(before);
    }
    free(copy);
    if (before[0]) go_to(before);
    return status;
}
