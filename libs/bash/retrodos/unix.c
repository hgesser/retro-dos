/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   unix.c: what Bash needs from Unix, see unix.h

   Inside of Bash a path looks like a:/dos/unix, because the backslash protects characters in
   the shell. PATH has both ; and : between the directories. Other programs get the usual
   form of DOS, and line ends are \r\n, as everywhere in Retro-DOS */

#include "unix.h"
#include "pwd.h"
#include "sys/select.h"
#include "sys/times.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <netname.h>
#include <nls.h>
#include "bdos.h"

int  bash_main(int argc, char **argv, char **env);
extern char **__argv;

/* These two levels are deep in recursion: expanding words and executing commands */
unsigned _stklen = 0x200000;

char **environ;

static int is_letter(char c)
{
    return (c | 32) >= 'a' && (c | 32) <= 'z';
}

static void turn_slashes(char *s, char from, char to)
{
    for (; *s; s++) if (*s == from) *s = to;
}

/* ---- Files ---- */

static const char *device(const char *path)
{
    if (strcmp(path, "/dev/null") == 0) return "nul";
    if (strcmp(path, "/dev/tty") == 0)  return "con";
    return path;
}

#undef stat
#undef fstat
static void fill(struct bash_stat *to, const struct stat *s, unsigned long number)
{
    memset(to, 0, sizeof *to);
    to->st_mode  = s->st_mode | 0644 | (S_ISDIR(s->st_mode) ? 0111 : 0);
    to->st_size  = s->st_size;
    to->st_blocks = (s->st_size + 511) / 512;
    to->st_mtime = to->st_atime = to->st_ctime = s->st_mtime;
    to->st_nlink = 1;
    to->st_uid   = getuid();
    to->st_gid   = getgid();
    to->st_ino   = number;
}

/* The number is made from the full name: the same file, the same number */
int bash_stat(const char *path, struct bash_stat *to)
{
    struct stat s;
    char full[PATH_SIZE];
    unsigned long number = 5381;
    if (!*path) {
        errno = ENOENT;
        return -1;
    }
    path = device(path);
    if (stat(path, &s) != 0) return -1;
    if (realpath(path, full)) path = full;
    for (const char *p = path; *p; p++) {
        char c = *p == '\\' ? '/' : is_letter(*p) ? *p | 32 : *p;
        number = number * 33 + (unsigned char)c;
    }
    fill(to, &s, number);
    if (S_ISREG(s.st_mode) && eaccess(path, X_OK) == 0) to->st_mode |= 0111;
    return 0;
}

int bash_fstat(int handle, struct bash_stat *to)
{
    struct stat s;
    if (fstat(handle, &s) != 0) return -1;
    fill(to, &s, handle + 1);
    return 0;
}

#undef open
int bash_open(const char *path, int flags, ...)
{
    return open(device(path), flags);
}

/* Replaces the XXXXXX at the end, with a name that does not exist yet */
char *mktemp(char *name)
{
    static unsigned count = 0;
    struct stat s;
    char *end = name + strlen(name) - 6;
    do {
        unsigned number = net_micros() + count++ * 7919;
        for (int i = 0; i < 6; i++, number /= 36)
            end[i] = "0123456789abcdefghijklmnopqrstuvwxyz"[number % 36];
    } while (stat(name, &s) == 0);
    return name;
}

/* A file is a program because of its extension, or because it begins with #! */
int eaccess(const char *path, int mode)
{
    struct stat s;
    if (stat(device(path), &s) != 0) return -1;
    if (!(mode & X_OK) || S_ISDIR(s.st_mode)) return 0;
    const char *dot = strrchr(path, '.');
    if (dot && (strcasecmp(dot, ".com") == 0 || strcasecmp(dot, ".exe") == 0
                || strcasecmp(dot, ".bat") == 0)) return 0;
    char start[2] = "";
    int file = open(path, O_RDONLY);
    if (file >= 0) {
        read(file, start, 2);
        close(file);
    }
    if (start[0] == '#' && start[1] == '!') return 0;
    errno = EACCES;
    return -1;
}

/* path was allocated. A directory with this name is no program */
char *bash_program(char *path)
{
    static const char endings[3][5] = { ".com", ".exe", ".bat" };
    struct stat s;
    size_t n = strlen(path);
    if (n == 0 || path[n - 1] == '/' || (stat(path, &s) == 0 && !S_ISDIR(s.st_mode))) return path;
    char *longer = malloc(n + 5);
    if (!longer) return path;
    for (int i = 0; i < 3; i++) {
        strcat(strcpy(longer, path), endings[i]);
        if (stat(longer, &s) == 0 && !S_ISDIR(s.st_mode)) {
            free(path);
            return longer;
        }
    }
    free(longer);
    return path;
}

void bash_cut_extension(char *name)
{
    char *dot = strrchr(name, '.');
    if (dot && dot > name && (strcasecmp(dot, ".com") == 0 || strcasecmp(dot, ".exe") == 0
                              || strcasecmp(dot, ".bat") == 0)) *dot = 0;
}

/* The file with the history, see build.mk. Its lines end as everywhere in DOS, and a new one
   takes the place of the old one */
#undef write
ssize_t bash_write_text(int handle, const void *from, size_t size)
{
    const char *s = from;
    size_t n = 0;
    char *text = malloc(2 * size + 1);
    if (!text) return -1;
    for (size_t i = 0; i < size; i++) {
        if (s[i] == '\n' && (i == 0 || s[i - 1] != '\r')) text[n++] = '\r';
        text[n++] = s[i];
    }
    const ssize_t done = write(handle, text, n);
    free(text);
    return done == (ssize_t)n ? (ssize_t)size : -1;
}

int bash_rename(const char *from, const char *to)
{
    unlink(to);
    return rename(from, to);
}

/* ---- Directories ---- */

#undef getcwd
char *bash_getcwd(char *buf, size_t size)
{
    char path[PATH_SIZE + 4];
    if (!getcwd(path, sizeof path)) return 0;
    turn_slashes(path, '\\', '/');
    *path |= 32;
    if (!buf) return strdup(path);
    if (strlen(path) >= size) {
        errno = ERANGE;
        return 0;
    }
    return strcpy(buf, path);
}

#undef chdir
int bash_chdir(const char *path)
{
    if (is_letter(path[0]) && path[1] == ':') {
        const int drive = (path[0] | 32) - 'a', before = getdisk();
        if (path[2] && chdir(path) != 0) return -1;
        setdisk(drive);
        if (getdisk() == drive) return 0;
        setdisk(before);
        errno = ENOENT;
        return -1;
    }
    return chdir(path);
}

/* A full name: with a drive, and with slashes */
char *bash_absolute(const char *path)
{
    char here[PATH_SIZE + 4] = "";
    const char *rest = path;
    if (is_letter(path[0]) && path[1] == ':') {
        here[0] = path[0] | 32;
        here[1] = ':';
        rest = path + 2;
        if (*rest != '/' && *rest != '\\') {            /* c:name */
            char dir[PATH_SIZE] = "";
            bdos_call2(0x47, *here - 'a' + 1, (uint64_t)dir);
            snprintf(here + 2, sizeof here - 2, *dir && *rest ? "/%s/" : "/%s", dir);
        }
    } else {
        here[0] = 'a' + getdisk();
        here[1] = ':';
    }
    char *full = malloc(strlen(here) + strlen(rest) + 1);
    if (!full) return 0;
    strcat(strcpy(full, here), rest);
    turn_slashes(full, '\\', '/');
    return full;
}

int bash_is_drive(const char *s, int i)
{
    return i > 0 && is_letter(s[i - 1]) && (i == 1 || s[i - 2] == ':' || s[i - 2] == ';')
           && (s[i + 1] == '/' || s[i + 1] == '\\');
}

/* ---- Programs ---- */

#undef execve

/* In PATH the directory of this program, \dos\unix, comes before \dos, so that the commands of
   Unix are found before those of DOS with the same names. Batch files expect the others */
static char *own_path, *dos_first;          /* with and without that, both with PATH= */

static char *unix_first(const char *entry)
{
    char dir[PATH_SIZE];
    strcpy(dir, __argv[0]);
    char *end = strrchr(dir, '\\');
    char *s = malloc(strlen(entry) + strlen(dir) + 2);
    if (!s || !end) return 0;
    *end = 0;
    turn_slashes(dir, '\\', '/');
    strlwr(dir);
    const size_t length = strlen(dir), parent = strrchr(dir, '/') ? strrchr(dir, '/') - dir : 0;
    int done = 0;
    strcpy(s, "PATH=");
    for (const char *list = entry + 5; *list; ) {
        const size_t n = strcspn(list, ";");
        const int own = n == length && strncasecmp(list, dir, n) == 0;
        if (!done && (own || (n == parent && strncasecmp(list, dir, n) == 0))) {
            strcat(s[5] ? strcat(s, ";") : s, dir);
            done = 1;
        }
        if (n > 0 && !own) strncat(s[5] ? strcat(s, ";") : s, list, n);
        list += n;
        if (*list) list++;
    }
    if (!done) strcat(s[5] ? strcat(s, ";") : s, dir);
    return s;
}

/* PATH as other programs know it */
static char *dos_path(const char *entry, int for_dos)
{
    if (for_dos && own_path && strcmp(entry, own_path) == 0) entry = dos_first;
    char *s = strdup(entry);
    if (!s) return 0;
    char *list = s + 5;
    for (int i = 0; list[i]; i++)
        if (list[i] == ':' && !bash_is_drive(list, i)) list[i] = ';';
    turn_slashes(list, '/', '\\');
    return s;
}

static int is_shell(const char *name)
{
    return strcmp(name, "sh") == 0 || strcmp(name, "bash") == 0;
}

/* The interpreters in the first line of scripts are where Unix has them: /bin/sh is this
   program, and others are looked for in PATH. "env" only starts what follows */
int bash_execve(const char *path, char *const argv[], char *const env[])
{
    struct stat s;
    char *program = bash_program(strdup(path));
    if (!program) return -1;
    int exists = stat(program, &s) == 0;
    if (exists && S_ISDIR(s.st_mode)) {
        free(program);
        errno = EACCES;
        return -1;
    }
    const char *dot = strrchr(program, '.'), *name = strrchr(path, '/');
    if (exists && !(dot && (strcasecmp(dot, ".com") == 0 || strcasecmp(dot, ".exe") == 0
                            || strcasecmp(dot, ".bat") == 0))) {
        free(program);
        errno = ENOEXEC;                /* a script, Bash looks into it */
        return -1;
    }

    /* Batch files and the commands inside of COMMAND.COM */
    const char *last = strrchr(program, '/');
    const int for_dos = (dot && strcasecmp(dot, ".bat") == 0)
                        || strcasecmp(last ? last + 1 : program, "command.com") == 0;

    int count = 0, change = -1;
    while (env && env[count]) count++;
    char **list = malloc((count + 1) * sizeof *list);
    if (!list) return -1;
    for (int i = 0; i <= count; i++) {
        list[i] = env ? env[i] : 0;
        if (list[i] && strncmp(list[i], "PATH=", 5) == 0) list[change = i] = dos_path(env[i], for_dos);
    }

    if (exists) {
        turn_slashes(program, '/', '\\');
        execve(program, argv, list);
    } else {
        name = name ? name + 1 : path;
        if (*path == '/' && strcmp(name, "env") == 0 && argv[1]) {
            name = argv[1];
            argv++;
        }
        errno = ENOENT;
        if (*path == '/' && is_shell(name)) execve(__argv[0], argv, list);
        else if (*path == '/') {
            extern char *bash_search(const char *name);
            char *found = bash_search(name);
            if (found) execve(found, argv, list);
            else errno = ENOENT;
        }
    }
    const int error = errno;
    if (change >= 0) free(list[change]);
    free(list);
    free(program);
    errno = error;
    return -1;
}

/* ---- The user and the time ---- */

struct passwd *getpwuid(uid_t)
{
    static struct passwd user = { "user", "", "a:/", "a:/dos/unix/bash.com", "", 1000, 1000 };
    struct stat s;
    static const char drives[][4] = { "c:/", "d:/" };   /* A: forgets everything */
    for (int i = 0; i < 2 && user.pw_dir[0] == 'a'; i++)
        if (stat(drives[i], &s) == 0) user.pw_dir = (char *)drives[i];
    return &user;
}

struct passwd *getpwnam(const char *name)
{
    struct passwd *user = getpwuid(0);
    return strcmp(name, user->pw_name) == 0 ? user : 0;
}

int gethostname(char *name, size_t size)
{
    return snprintf(name, size, "retro-dos") < (int)size ? 0 : -1;
}

clock_t times(struct tms *t)
{
    memset(t, 0, sizeof *t);
    return net_micros() / 10000;
}

int isnetconn(int)
{
    return 0;
}

int select(int n, fd_set *in, fd_set *, fd_set *, struct timeval *wait)
{
    const uint64_t start = net_micros();
    const uint64_t micros = wait ? wait->tv_sec * 1000000UL + wait->tv_usec : 0;
    for (;;) {
        for (int i = 0; in && i < n; i++)
            if (FD_ISSET(i, in) && (!isatty(i) || bdos_call(0x0B, 0))) {
                *in = 1UL << i;
                return 1;
            }
        if (bdos_call(0x33, BREAK_QUERY)) {
            usleep(20);                 /* calls what trap or Bash want to do */
            errno = EINTR;
            return -1;
        }
        if (wait && net_micros() - start >= micros) {
            if (in) *in = 0;
            return 0;
        }
    }
}

/* ---- Start ---- */

// Only the BDOS notices Ctrl-C. So ask it now and then, otherwise "while :; do :; done" never ends
void bash_poll_break(void)
{
    static clock_t last;
    const clock_t now = clock();
    if (now - last < CLOCKS_PER_SEC / 20) return;
    last = now;
    const int error = errno;
    usleep(20);                     // looks at the keyboard at least once
    errno = error;
}

int main(int argc, char **argv)
{
    /* The environment as an array. Only PATH has to change */
    int count = 0;
    for (const char *s = __environment; *s; s += strlen(s) + 1) count++;
    char **env = malloc((count + 3) * sizeof *env);
    if (!env) return 1;
    count = 0;
    for (const char *s = __environment; *s; s += strlen(s) + 1) {
        if (strncmp(s, "PATH=", 5) == 0) {
            char *list = strdup(s);
            turn_slashes(list, '\\', '/');
            dos_first = list;
            own_path = unix_first(list);
            env[count++] = own_path ? own_path : list;
        } else {
            env[count++] = (char *)s;
        }
    }
    if (!getenv("TERM")) env[count++] = "TERM=linux";
    if (!getenv("HOME")) {
        char *home = malloc(5 + 4);
        env[count++] = strcat(strcpy(home, "HOME="), getpwuid(0)->pw_dir);
    }
    env[count] = 0;
    environ = env;

    /* The name for messages: "bash" or "sh". execve() still needs the full one */
    char **args = malloc((argc + 1) * sizeof *args);
    if (!args) return 1;
    memcpy(args, argv, (argc + 1) * sizeof *args);
    const char *name = argv[0];
    for (const char *t = name; *t; t++) if (*t == '\\' || *t == '/' || *t == ':') name = t + 1;
    args[0] = strdup(name);
    args[0][strcspn(args[0], ".")] = 0;
    strlwr(args[0]);
    return bash_main(argc, args, env);
}
