/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   unix.c: what BusyBox needs from Unix, see unix.h

   The commands write names with slashes, as in a:/dos/unix, and take both forms. Those for
   texts do not see the \r of \r\n, and write \r\n at the end of every line, as everywhere in
   Retro-DOS. The others, for example cat, head and wc, leave every byte as it is */

#include "unix.h"
#include "fnmatch.h"
#include "grp.h"
#include "pwd.h"
#include "poll.h"
#include "sys/utsname.h"
#include <ctype.h>
#include <glob.h>
#include <netname.h>
#include <nls.h>
#include "bdos.h"
#include "version.h"

int busybox_start(int argc, char **argv);

/* find, du and rm -r go deep into directories */
unsigned _stklen = 0x100000;

#undef st_mtime
#undef stat
#undef fstat
#undef open
#undef access
#undef read
#undef close
#undef dup2
#undef fopen
#undef fdopen
#undef write
#undef rename
#undef unlink
#undef rmdir
#undef mkdir
#undef getcwd
#undef realpath
#undef chdir
#undef getenv
#undef execvp
#undef strftime

static int is_drive(const char *path)
{
    return isalpha((unsigned char)path[0]) && path[1] == ':';
}

static void turn_slashes(char *s, char from, char to)
{
    for (; *s; s++) if (*s == from) *s = to;
}

/* What follows the last slash or the drive */
static const char *last_part(const char *path)
{
    const char *last = path;
    for (; *path; path++) if (*path == '/' || *path == '\\' || *path == ':') last = path + 1;
    return last;
}

/* ---- Lines ---- */

/* These commands see every byte, and what they write is what they have read. Even they write
   \r\n to the screen */
static const char raw_in[]  = " base64 cat cksum cmp dd diff dos2unix head hexdump od split"
                              " strings tail tee tr unix2dos wc xxd ";
static const char raw_out[] = " base64 cat dd dos2unix head split tail tee tr unix2dos ";

static int text_in = 1, text_out = 1;

/* Some commands read and write texts without a FILE, so \r\n becomes \n here, and back again */
static int text_read, text_write;

static int is_in(const char *list, const char *name)
{
    const size_t n = strlen(name);
    for (const char *s = list; (s = strstr(s, name)); s++)
        if (s > list && s[-1] == ' ' && s[n] == ' ') return 1;
    return 0;
}

FILE *rd_fdopen(int handle, const char *mode)
{
    char binary[8];
    snprintf(binary, sizeof binary, "%.4sb", mode);
    FILE *f = fdopen(handle, binary);
    if (f && (*mode == 'r' ? text_in : text_out)) __set_text(f, TEXT_UNIX);
    return f;
}

FILE *rd_fopen(const char *path, const char *mode)
{
    const int plus = strchr(mode, '+') != 0;
    const int flags = (plus ? O_RDWR : *mode == 'r' ? O_RDONLY : O_WRONLY)
                      | (*mode == 'w' ? O_CREAT | O_TRUNC : *mode == 'a' ? O_CREAT | O_APPEND : 0);
    const int handle = rd_open(path, flags);
    if (handle < 0) return 0;
    FILE *f = rd_fdopen(handle, mode);
    if (!f) close(handle);
    return f;
}

/* Messages and the output of some commands come directly here */
ssize_t rd_write(int handle, const void *data, size_t n)
{
    static char last;
    const char *from = data;
    const int convert = handle == 1 || handle == 2 ? isatty(handle) : text_write;
    if (n == 0 || !convert) return write(handle, data, n);
    char buf[1024];
    size_t used = 0;
    for (size_t i = 0; i < n; i++) {
        if (used + 2 > sizeof buf) {
            if (write(handle, buf, used) < 0) return -1;
            used = 0;
        }
        if (from[i] == '\n' && last != '\r') buf[used++] = '\r';
        buf[used++] = last = from[i];
    }
    return write(handle, buf, used) < 0 ? -1 : (ssize_t)n;
}

/* ---- Files ---- */

/* The name as the BDOS wants it: one slash between directories and none at the end. The result
   is good for the next seven calls */
static const char *clean(const char *path)
{
    static char names[8][PATH_SIZE];
    static int turn;
    if (strcmp(path, "/dev/null") == 0 || strcmp(path, "/dev/zero") == 0) return "nul";
    if (strcmp(path, "/dev/tty") == 0) return "con";
    if (strlen(path) >= PATH_SIZE) return path;         /* the BDOS refuses it */
    char *to = names[turn++ % 8];
    const int start = is_drive(path) ? 2 : 0;
    int n = 0;
    for (; *path; path++) {
        const int slash = *path == '/' || *path == '\\';
        if (slash && n > start && to[n - 1] == '/') continue;
        to[n++] = slash ? '/' : *path;
    }
    if (n > start + 1 && to[n - 1] == '/') n--;
    to[n] = 0;
    return to;
}

static int is_program_name(const char *path)
{
    const char *dot = strrchr(path, '.');
    return dot && (strcasecmp(dot, ".com") == 0 || strcasecmp(dot, ".exe") == 0
                   || strcasecmp(dot, ".bat") == 0);
}

/* A file is a program because of its extension, or because it begins with #! */
static int is_program(const char *path)
{
    if (is_program_name(path)) return 1;
    const char *dot = strrchr(last_part(path), '.');
    if (dot && strcasecmp(dot, ".sh") != 0) return 0;       /* saves reading all files */
    char start[2] = "";
    int file = open(path, O_RDONLY);
    if (file < 0) return 0;
    read(file, start, 2);
    close(file);
    return start[0] == '#' && start[1] == '!';
}

static void fill(struct rd_stat *to, const struct stat *s, unsigned long number)
{
    memset(to, 0, sizeof *to);
    to->st_mode    = s->st_mode | (S_ISDIR(s->st_mode) ? 0755 : S_ISREG(s->st_mode) ? 0644 : 0666);
    to->st_size    = s->st_size;
    to->st_blocks  = (s->st_size + 511) / 512;
    to->st_blksize = 32768;
    to->st_mtim.tv_sec = to->st_atim.tv_sec = to->st_ctim.tv_sec = s->st_mtime;
    to->st_nlink   = 1;
    to->st_uid     = getuid();
    to->st_gid     = getgid();
    to->st_ino     = number;
    to->st_dev     = 1;
}

/* The number is made from the full name: the same file, the same number */
int rd_stat(const char *path, struct rd_stat *to)
{
    struct stat s;
    char full[PATH_SIZE];
    unsigned long number = 5381;
    if (!*path) {
        errno = ENOENT;
        return -1;
    }
    path = clean(path);
    if (stat(path, &s) != 0) return -1;
    const char *name = bdos_call2(0x60, (uint64_t)path, (uint64_t)full) == 0 ? full : path;
    for (const char *p = name; *p; p++)
        number = number * 33 + (*p == '\\' ? '/' : tolower((unsigned char)*p));
    fill(to, &s, number & 0xFFFFFFFF);
    to->st_dev = is_drive(name) ? tolower((unsigned char)*name) - 'a' + 1 : 1;
    if (!S_ISREG(s.st_mode)) return 0;
    if (bdos_call(0x43, (uint64_t)path) & FA_RDONLY) to->st_mode &= ~0222;
    if (is_program(path)) to->st_mode |= 0111;
    return 0;
}

int rd_fstat(int handle, struct rd_stat *to)
{
    struct stat s;
    if (fstat(handle, &s) != 0) return -1;
    fill(to, &s, 0x100000000 + handle);         /* not a file with a known name */
    return 0;
}

static char written_path[PATH_SIZE];            /* for ftruncate() */
static int  written_handle = -1;
static int  zero_handle = -1;                   /* of /dev/zero */

ssize_t rd_read(int handle, void *data, size_t n)
{
    if (handle == zero_handle && handle >= 0) {
        memset(data, 0, n);
        return n;
    }
    ssize_t got = read(handle, data, n);
    if (!text_read || got <= 0) return got;
    char *s = data;
    ssize_t used = 0;
    for (ssize_t i = 0; i < got; i++) {
        if (s[i] == '\r' && i + 1 < got && s[i + 1] == '\n') continue;
        s[used++] = s[i];
    }
    char next;
    if (s[used - 1] == '\r' && read(handle, &next, 1) == 1) {
        if (next == '\n') s[used - 1] = '\n';
        else if (used < (ssize_t)n) s[used++] = next;
        else lseek(handle, -1, SEEK_CUR);
    }
    return used;
}

/* Does a file have lines with \r\n? */
int rd_has_cr(int handle)
{
    char buf[4096];
    int found = 0, last = 0;
    ssize_t n;
    if (lseek(handle, 0, SEEK_SET) < 0) return 0;
    while (!found && (n = read(handle, buf, sizeof buf)) > 0)
        for (ssize_t i = 0; i < n; last = buf[i++]) if (buf[i] == '\n' && last == '\r') found = 1;
    lseek(handle, 0, SEEK_SET);
    return found;
}

int rd_dup2(int from, int to)
{
    const int is_zero = from == zero_handle && from >= 0;
    const int result = dup2(from, to);
    if (is_zero) zero_handle = to;
    else if (to == zero_handle) zero_handle = -1;
    return result;
}

int rd_close(int handle)
{
    if (handle == zero_handle) zero_handle = -1;
    return close(handle);
}

int rd_open(const char *path, int flags, ...)
{
    struct stat s;
    if (strncmp(path, "/dev/std", 8) == 0 && !(flags & O_CREAT && flags & O_EXCL)) {
        const char *name = path + 8;
        if (strcmp(name, "in") == 0)  return dup(0);
        if (strcmp(name, "out") == 0) return dup(1);
        if (strcmp(name, "err") == 0) return dup(2);
    }
    const int is_zero = strcmp(path, "/dev/zero") == 0;
    path = clean(path);
    const int handle = open(path, flags);
    if (is_zero) zero_handle = handle;
    if (handle >= 0) {
        if (flags & 3) snprintf(written_path, sizeof written_path, "%s", path), written_handle = handle;
        return handle;
    }
    const int error = errno;
    errno = stat(path, &s) == 0 && S_ISDIR(s.st_mode) ? EISDIR : error;
    return -1;
}

int rd_access(const char *path, int mode)
{
    struct rd_stat s;
    if (rd_stat(path, &s) != 0) return -1;
    if (((mode & W_OK) && !(s.st_mode & 0200)) || ((mode & X_OK) && !(s.st_mode & 0100))) {
        errno = EACCES;
        return -1;
    }
    return 0;
}

static char **to_delete;
static int to_delete_count;

static void delete_files(void)
{
    fflush(0);
    for (int i = 3; i < getdtablesize(); i++) close(i);
    while (to_delete_count > 0) unlink(to_delete[--to_delete_count]);
}

/* In Unix only the directory says whether a file may go */
int rd_unlink(const char *path)
{
    path = clean(path);
    if (unlink(path) == 0) return 0;
    const int error = errno;
    const int64_t attr = bdos_call(0x43, (uint64_t)path);
    if (attr >= 0 && (attr & FILE_DIR)) {
        errno = EISDIR;
        return -1;
    }
    if (attr >= 0 && (attr & FA_RDONLY)) {
        setattr(path, attr & ~FA_RDONLY);
        if (unlink(path) == 0) return 0;
        setattr(path, attr);
    }
    if (error == EACCES && attr >= 0) {
        /* Unix deletes an open file when it is closed. Here it has to wait for the end */
        char **more = realloc(to_delete, (to_delete_count + 1) * sizeof *more);
        if (more) {
            to_delete = more;
            if (to_delete_count == 0) atexit(delete_files);
            to_delete[to_delete_count++] = strdup(path);
            return 0;
        }
    }
    errno = error;
    return -1;
}

/* The new name may belong to a file, which is then replaced */
int rd_rename(const char *from, const char *to)
{
    struct rd_stat a, b;
    from = clean(from);
    to = clean(to);
    if (rd_stat(from, &a) != 0) return -1;
    if (rd_stat(to, &b) == 0 && (a.st_dev != b.st_dev || a.st_ino != b.st_ino)) {
        if (a.st_dev != b.st_dev) {
            errno = EXDEV;
            return -1;
        }
        if (S_ISDIR(b.st_mode) && !S_ISDIR(a.st_mode)) {
            errno = EISDIR;
            return -1;
        }
        if (S_ISDIR(a.st_mode) && !S_ISDIR(b.st_mode)) {
            errno = ENOTDIR;
            return -1;
        }
        if ((S_ISDIR(b.st_mode) ? rmdir(to) : rd_unlink(to)) != 0) return -1;
    }
    return rename(from, to);
}

int rd_rmdir(const char *path)
{
    return rmdir(clean(path));
}

int rd_mkdir(const char *path, mode_t)
{
    struct stat s;
    path = clean(path);
    if (stat(path, &s) == 0) {
        errno = EEXIST;
        return -1;
    }
    return mkdir(path);
}

char *rd_getcwd(char *buf, size_t size)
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

char *rd_realpath(const char *path, char *full)
{
    char *found = realpath(clean(path), full);
    if (!found) return 0;
    turn_slashes(found, '\\', '/');
    if (is_drive(found)) *found |= 32;
    const size_t n = strlen(found);
    if (n > 3 && strcmp(found + n - 2, "/.") == 0) found[n > 4 ? n - 2 : 3] = 0;
    return found;
}

int rd_chdir(const char *path)
{
    if (chdir(clean(path)) != 0) return -1;
    if (is_drive(path)) setdisk((path[0] | 32) - 'a');
    return 0;
}

int chmod(const char *path, mode_t mode)
{
    path = clean(path);
    const int64_t attr = bdos_call(0x43, (uint64_t)path);
    if (attr < 0) {
        errno = ENOENT;
        return -1;
    }
    if (attr & FILE_DIR) return 0;
    return setattr(path, (attr & ~FA_RDONLY) | (mode & 0200 ? 0 : FA_RDONLY));
}

int fchmod(int, mode_t)
{
    return 0;
}

/* FAT knows only the time of the last change, in steps of two seconds. Directories keep theirs */
static int set_time(int handle, const struct timespec times[2])
{
    time_t when = times && times[1].tv_nsec != UTIME_NOW ? times[1].tv_sec : time(0);
    if (times && times[1].tv_nsec == UTIME_OMIT) return 0;
    const struct tm *t = localtime(&when);
    int year = t->tm_year - 80;
    if (year < 0 || year > 127) {
        errno = EINVAL;
        return -1;
    }
    const int date = year << 9 | (t->tm_mon + 1) << 5 | t->tm_mday;
    const int of_day = t->tm_hour << 11 | t->tm_min << 5 | t->tm_sec / 2;
    if ((int64_t)bdos_call3(0x57, handle, date, of_day) >= 0) return 0;
    errno = EACCES;
    return -1;
}

int futimens(int handle, const struct timespec times[2])
{
    return set_time(handle, times);
}

int utimensat(int, const char *path, const struct timespec times[2], int)
{
    path = clean(path);
    const int64_t attr = bdos_call(0x43, (uint64_t)path);
    if (attr < 0) {
        errno = ENOENT;
        return -1;
    }
    if (attr & FILE_DIR) return 0;
    if (attr & FA_RDONLY) setattr(path, attr & ~FA_RDONLY);
    const int handle = open(path, O_RDWR);
    int result = handle < 0 ? -1 : set_time(handle, times);
    if (handle >= 0) close(handle);
    if (attr & FA_RDONLY) setattr(path, attr);
    return result;
}

int utimes(const char *path, const struct timeval times[2])
{
    if (!times) return utimensat(0, path, 0, 0);
    const struct timespec both[2] = { { times[0].tv_sec, 0 }, { times[1].tv_sec, 0 } };
    return utimensat(0, path, both, 0);
}

static int not_here(void)
{
    errno = ENOSYS;
    return -1;
}

int link(const char *, const char *)        { return not_here(); }
int symlink(const char *, const char *)     { return not_here(); }
int mknod(const char *, mode_t, dev_t)      { return not_here(); }
int mkfifo(const char *, mode_t)            { return not_here(); }

ssize_t readlink(const char *path, char *, size_t)
{
    struct rd_stat s;
    if (rd_stat(path, &s) == 0) errno = EINVAL;     /* exists, and is no link */
    return -1;
}

/* A * never begins with the dot of a hidden file if FNM_PERIOD is set */
int fnmatch(const char *pattern, const char *name, int flags)
{
    const char *start = name;
    for (;; pattern++) {
        unsigned char c = *pattern, n = *name;
        const int hidden = (flags & FNM_PERIOD) && n == '.' &&
                           (name == start || ((flags & FNM_PATHNAME) && name[-1] == '/'));
        switch (c) {
            case 0:
                return n ? FNM_NOMATCH : 0;
            case '?':
                if (!n || hidden || (n == '/' && (flags & FNM_PATHNAME))) return FNM_NOMATCH;
                break;
            case '*':
                while (pattern[1] == '*') pattern++;
                if (hidden) return FNM_NOMATCH;
                for (;; name++) {
                    /* Inside of the name a dot is not the first character any more */
                    const int rest = name > start ? flags & ~FNM_PERIOD : flags;
                    if (fnmatch(pattern + 1, name, rest) == 0) return 0;
                    if (!*name || (*name == '/' && (flags & FNM_PATHNAME))) return FNM_NOMATCH;
                }
            case '[': {
                if (!n || hidden || (n == '/' && (flags & FNM_PATHNAME))) return FNM_NOMATCH;
                const char *p = pattern + 1;
                const int other = *p == '!' || *p == '^';
                const int fold = flags & FNM_CASEFOLD;
                if (fold) n = tolower(n);
                int found = 0;
                p += other;
                for (const char *first = p; *p && (*p != ']' || p == first); p++) {
                    if (p[0] == '[' && p[1] == ':') {
                        static const struct { char name[8]; int (*is)(int); } classes[] = {
                            { "alnum", isalnum }, { "alpha", isalpha }, { "cntrl", iscntrl },
                            { "digit", isdigit }, { "graph", isgraph }, { "lower", islower },
                            { "print", isprint }, { "punct", ispunct }, { "space", isspace },
                            { "upper", isupper }, { "xdigit", isxdigit } };
                        const char *end = strstr(p, ":]");
                        if (end) {
                            for (size_t i = 0; i < sizeof classes / sizeof *classes; i++)
                                if (strlen(classes[i].name) == (size_t)(end - p - 2)
                                    && memcmp(classes[i].name, p + 2, end - p - 2) == 0
                                    && classes[i].is(n)) found = 1;
                            p = end + 1;
                            continue;
                        }
                    }
                    if (*p == '\\' && p[1] && !(flags & FNM_NOESCAPE)) p++;
                    unsigned char low = *p, high = low;
                    if (p[1] == '-' && p[2] && p[2] != ']') {
                        p += 2;
                        if (*p == '\\' && p[1] && !(flags & FNM_NOESCAPE)) p++;
                        high = *p;
                    }
                    if (fold) low = tolower(low), high = tolower(high);
                    if (n >= low && n <= high) found = 1;
                }
                if (!*p) {                              /* no ] at all */
                    if (*name != '[') return FNM_NOMATCH;
                    break;
                }
                if (found == other) return FNM_NOMATCH;
                pattern = p;
                break;
            }
            case '\\':
                if (!(flags & FNM_NOESCAPE) && pattern[1]) c = *++pattern;
                [[fallthrough]];
            default:
                if (c != n && !((flags & FNM_CASEFOLD) && tolower(c) == tolower(n)))
                    return FNM_NOMATCH;
        }
        name++;
    }
}

/* ---- The environment ---- */

char **environ;

static int find_variable(const char *name, size_t n)
{
    int i = 0;
    for (; environ && environ[i]; i++)
        if (strncmp(environ[i], name, n) == 0 && environ[i][n] == '=') break;
    return i;
}

char *rd_getenv(const char *name)
{
    if (!environ) return 0;
    const size_t n = strlen(name);
    const char *s = environ[find_variable(name, n)];
    return s ? (char *)s + n + 1 : 0;
}

int rd_putenv(char *text)
{
    const int i = find_variable(text, strcspn(text, "="));
    if (!environ || !environ[i]) {
        /* env -i has its own small array or none, so always take a new one */
        char **more = malloc((i + 2) * sizeof *more);
        if (!more) return -1;
        if (i) memcpy(more, environ, i * sizeof *more);
        more[i + 1] = 0;
        environ = more;
    }
    environ[i] = text;
    return 0;
}

int rd_setenv(const char *name, const char *value, int overwrite)
{
    if (!overwrite && rd_getenv(name)) return 0;
    char *text = malloc(strlen(name) + strlen(value) + 2);
    if (!text) return -1;
    return rd_putenv(strcat(strcat(strcpy(text, name), "="), value));
}

int rd_unsetenv(const char *name)
{
    int i = find_variable(name, strlen(name));
    for (; environ && environ[i]; i++) environ[i] = environ[i + 1];
    return 0;
}

/* ---- Programs ---- */

/* path was allocated. A directory with this name is no program */
char *rd_program(char *path)
{
    static const char endings[3][5] = { ".com", ".exe", ".bat" };
    struct stat s;
    const size_t n = strlen(path);
    if (!*last_part(path) || (stat(path, &s) == 0 && !S_ISDIR(s.st_mode))) return path;
    char *longer = malloc(n + 5);
    for (int i = 0; longer && i < 3; i++) {
        strcat(strcpy(longer, path), endings[i]);
        if (stat(longer, &s) == 0 && !S_ISDIR(s.st_mode)) {
            free(path);
            return longer;
        }
    }
    free(longer);
    return path;
}

/* The next program of this name in PATH, as find_executable() of BusyBox. In new memory */
char *rd_find_program(const char *name, char **list)
{
    while (*list) {
        const size_t n = strcspn(*list, ";");
        const char *dir = *list;
        *list = dir[n] ? *list + n + 1 : 0;
        if (n == 0) continue;
        char *path = malloc(n + strlen(name) + 7);
        if (!path) return 0;
        memcpy(path, dir, n);
        path[n] = 0;
        turn_slashes(path, '\\', '/');
        if (path[n - 1] != '/' && path[n - 1] != ':') strcat(path, "/");
        path = rd_program(strcat(path, name));
        if (is_drive(path)) *path |= 32;
        if (rd_access(path, X_OK) == 0) {
            struct stat s;
            if (stat(path, &s) == 0 && S_ISREG(s.st_mode)) return path;
        }
        free(path);
    }
    return 0;
}

/* Where execvp() finds a program, 0 = nowhere. As everywhere in DOS the current directory
   comes first */
char *rd_which(const char *name)
{
    struct stat s;
    char *path = rd_program(strdup(name));
    if (stat(path, &s) == 0 && !S_ISDIR(s.st_mode)) return path;
    free(path);
    if (last_part(name) != name) {
        /* /bin/sh and others that Unix has in directories of its own */
        if (*name != '/') return 0;
        name = last_part(name);
    }
    char *list = rd_getenv("PATH");
    return rd_find_program(name, &list);
}

int rd_execvp(const char *name, char *const argv[])
{
    char *path = rd_which(name), start[PATH_SIZE] = "";
    if (!path) {
        errno = ENOENT;
        return -1;
    }

    /* A script: start what the first line names, with the script as its argument */
    if (!is_program_name(path)) {
        int count = 0;
        const int file = open(path, O_RDONLY);
        if (file >= 0) {
            read(file, start, sizeof start - 1);
            close(file);
        }
        if (start[0] != '#' || start[1] != '!') {
            errno = EACCES;
            return -1;
        }
        char *shell = strtok(start + 2, " \t\r\n"), *option = 0;
        if (start[2 + strcspn(start + 2, " \t\r\n")] == 0) option = strtok(0, "\r\n");
        if (shell && option && strcmp(last_part(shell), "env") == 0) {
            shell = strtok(option, " \t");
            option = strtok(0, "");
        }
        while (argv[count]) count++;
        char **more = malloc((count + 3) * sizeof *more);
        if (!shell || !more) return -1;
        int n = 0;
        more[n++] = shell;
        if (option) more[n++] = option;
        more[n++] = path;
        for (int i = 1; i <= count; i++) more[n++] = argv[i];
        free(path);
        path = rd_which(shell);
        if (!path || !is_program_name(path)) {
            errno = ENOENT;
            return -1;
        }
        argv = more;
    }

    /* As Bash does. main() sees from it that the arguments are complete */
    rd_setenv("_", path, 1);
    turn_slashes(path, '/', '\\');
    return execve(path, argv, environ);
}

/* awk and others start commands. Those for Unix expect a shell of Unix, so that is Bash if it
   is there. It returns only in the parent */
static int run_shell(const char *command, int in, int out)
{
    char *shell = rd_which("bash");
    fflush(0);
    const pid_t child = fork();
    if (child == 0) {
        if (in >= 0)  dup2(in, 0),  close(in);
        if (out >= 0) dup2(out, 1), close(out);
        char *argv[] = { "sh", shell ? "-c" : "/c", (char *)command, 0 };
        if (!shell) shell = rd_getenv("COMSPEC");
        rd_execvp(shell ? shell : "command.com", argv);
        _exit(127);
    }
    free(shell);
    int status = -1;
    if (child > 0) waitpid(child, &status, 0);
    return status;
}

int rd_system(const char *command)
{
    return run_shell(command, -1, -1);
}

/* What reads from a pipe runs when everything was written */
#define PIPES 16
static struct {
    FILE *f;
    char *command;
    int   in, status;
} pipes[PIPES];

FILE *rd_popen(const char *command, const char *mode)
{
    int i = 0, ends[2];
    while (i < PIPES && pipes[i].f) i++;
    if (i == PIPES) {
        errno = EMFILE;
        return 0;
    }
    if (pipe(ends) != 0) return 0;
    pipes[i].command = 0;
    if (*mode == 'r') {
        pipes[i].status = run_shell(command, -1, ends[1]);
        close(ends[1]);
    } else {
        pipes[i].command = strdup(command);
        pipes[i].in = ends[0];
    }
    pipes[i].f = rd_fdopen(ends[*mode != 'r'], mode);
    return pipes[i].f;
}

int rd_pclose(FILE *f)
{
    int i = 0;
    while (i < PIPES && pipes[i].f != f) i++;
    if (!f || i == PIPES) {
        errno = EINVAL;
        return -1;
    }
    fclose(f);
    pipes[i].f = 0;
    if (pipes[i].command) {
        pipes[i].status = run_shell(pipes[i].command, pipes[i].in, -1);
        close(pipes[i].in);
        free(pipes[i].command);
    }
    return pipes[i].status;
}

/* ---- The user, the system and the time ---- */

struct passwd *getpwuid(uid_t uid)
{
    static struct passwd user = { "user", "", "", "a:/", "a:/dos/unix/bash.com", 1000, 1000 };
    return uid == user.pw_uid ? &user : 0;
}

struct passwd *getpwnam(const char *name)
{
    return strcmp(name, "user") == 0 ? getpwuid(1000) : 0;
}

struct group *getgrgid(gid_t gid)
{
    static char *members[] = { 0 };
    static struct group group = { "users", "", 1000, members };
    return gid == group.gr_gid ? &group : 0;
}

struct group *getgrnam(const char *name)
{
    return strcmp(name, "users") == 0 ? getgrgid(1000) : 0;
}

int getgroups(int size, gid_t *list)
{
    if (size > 0) *list = 1000;
    return 1;
}

int uname(struct utsname *u)
{
    *u = (struct utsname){ "Retro-DOS", "retro-dos", OS_VERSION, "", "aarch64" };
    return 0;
}

/* There is no time zone, so leave out its name together with the space after it */
size_t rd_strftime(char *buf, size_t size, const char *format, const struct tm *t)
{
    char *copy = strdup(format), *zone;
    if (!copy) return 0;
    while ((zone = strstr(copy, "%Z "))) memmove(zone, zone + 3, strlen(zone + 3) + 1);
    const size_t n = strftime(buf, size, copy, t);
    free(copy);
    return n;
}

long sysconf(int what)
{
    return what == _SC_ARG_MAX ? 65536 : what == _SC_CLK_TCK ? 100 : -1;
}

int clock_gettime(clockid_t clock, struct timespec *t)
{
    if (clock == CLOCK_REALTIME) return timespec_get(t, TIME_UTC) == TIME_UTC ? 0 : -1;
    const uint64_t now = net_micros();
    t->tv_sec  = now / 1000000;
    t->tv_nsec = now % 1000000 * 1000;
    return 0;
}

int clock_settime(clockid_t, const struct timespec *when)
{
    const struct tm *t = localtime(&when->tv_sec);
    struct date_time d = { 0 };
    d.year   = t->tm_year + 1900;
    d.month  = t->tm_mon + 1;
    d.day    = t->tm_mday;
    d.hour   = t->tm_hour;
    d.minute = t->tm_min;
    d.second = t->tm_sec;
    if ((int64_t)bdos_call(0x2B, (uint64_t)&d) == 0 && (int64_t)bdos_call(0x2D, (uint64_t)&d) == 0)
        return 0;
    errno = EINVAL;
    return -1;
}

/* ---- Less common functions ---- */

int rand(void)
{
    return (random() & 0x7FFF) << 16 ^ (random() & 0x7FFF) << 8 ^ (random() & 0xFF);
}

int getgrouplist(const char *, gid_t group, gid_t *list, int *count)
{
    if (*count > 0) *list = group;
    return *count = 1;
}

/* BusyBox has these where it looks for processes */
const char *get_cached_username(uid_t uid)
{
    return uid == 1000 ? "user" : "?";
}

const char *get_cached_groupname(gid_t gid)
{
    return gid == 1000 ? "users" : "?";
}

int poll(struct pollfd *files, nfds_t count, int)
{
    for (nfds_t i = 0; i < count; i++) files[i].revents = files[i].events;
    return count;
}

/* Replaces the XXXXXX at the end, with a name that does not exist yet */
char *mktemp(char *name)
{
    static unsigned count;
    struct stat s;
    size_t n = strlen(name);
    if (n < 6 || strcmp(name + n - 6, "XXXXXX") != 0) {
        errno = EINVAL;
        return 0;
    }
    /* Without a directory \tmp they go to drive A:, which is in memory */
    if (strncmp(name, "/tmp/", 5) == 0 && stat("/tmp", &s) != 0)
        memmove(name, "a:/", 3), memmove(name + 3, name + 5, n - 4), n -= 2;
    do {
        unsigned number = net_micros() + count++ * 7919;
        for (int i = 0; i < 6; i++, number /= 36)
            name[n - 6 + i] = "0123456789abcdefghijklmnopqrstuvwxyz"[number % 36];
    } while (stat(name, &s) == 0);
    return name;
}

int mkstemp(char *name)
{
    return mktemp(name) ? rd_open(name, O_RDWR | O_CREAT | O_EXCL) : -1;
}

/* Only for the standard input */
FILE *freopen(const char *path, const char *, FILE *f)
{
    const int file = rd_open(path, O_RDONLY);
    if (file < 0) return 0;
    dup2(file, fileno(f));
    close(file);
    rewind(f);
    return f;
}

/* The BDOS cannot make a file shorter, only empty. So write its beginning again */
int ftruncate(int handle, off_t size)
{
    const off_t here = lseek(handle, 0, SEEK_CUR), end = lseek(handle, 0, SEEK_END);
    if (here < 0 || end < 0) return -1;
    if (size > end) {
        static const char zeros[4096];
        for (off_t n = size - end; n > 0; n -= sizeof zeros)
            if (write(handle, zeros, n < (off_t)sizeof zeros ? n : (off_t)sizeof zeros) < 0) return -1;
    } else if (size < end) {
        if (handle != written_handle) return not_here();
        char *data = malloc(size + 1);
        if (!data) return -1;
        close(handle);
        int file = open(written_path, O_RDONLY);
        const int complete = file >= 0 && read(file, data, size) == size;
        if (file >= 0) close(file);
        file = open(written_path, O_RDWR | (complete ? O_TRUNC : 0));
        if (file >= 0 && file != handle) {
            dup2(file, handle);
            close(file);
        }
        const int done = file >= 0 && complete && write(handle, data, size) == size;
        free(data);
        if (!done) {
            errno = EIO;
            return -1;
        }
    }
    lseek(handle, here, SEEK_SET);
    return 0;
}

int alphasort(const struct dirent **a, const struct dirent **b)
{
    return strcmp((*a)->d_name, (*b)->d_name);
}

int scandir(const char *path, struct dirent ***list, int (*wanted)(const struct dirent *),
            int (*compare)(const struct dirent **, const struct dirent **))
{
    DIR *dir = opendir(path);
    if (!dir) return -1;
    int count = 0;
    *list = 0;
    for (struct dirent *d; (d = readdir(dir)); ) {
        if (wanted && !wanted(d)) continue;
        struct dirent **more = realloc(*list, (count + 1) * sizeof *more), *copy = malloc(sizeof *d);
        if (!more || !copy) break;
        *copy = *d;
        *list = more;
        more[count++] = copy;
    }
    closedir(dir);
    if (compare) qsort(*list, count, sizeof **list, (int (*)(const void *, const void *))compare);
    return count;
}

static const char *number(const char *s, int digits, int low, int high, int *result)
{
    int n = 0, used = 0;
    while (*s == ' ') s++;
    for (; used < digits && isdigit((unsigned char)*s); used++) n = n * 10 + *s++ - '0';
    if (!used || n < low || n > high) return 0;
    *result = n;
    return s;
}

/* The full name or its first three letters */
static const char *word(const char *s, const char *const *names, int count, int *result)
{
    for (int i = 0; i < count; i++) {
        const size_t n = strlen(names[i]);
        const size_t take = strncasecmp(s, names[i], n) == 0 ? n : 3;
        if (strncasecmp(s, names[i], take) != 0) continue;
        *result = i;
        return s + take;
    }
    return 0;
}

char *strptime(const char *s, const char *format, struct tm *t)
{
    static const char *const days[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday",
        "Friday", "Saturday" };
    static const char *const months[] = { "January", "February", "March", "April", "May",
        "June", "July", "August", "September", "October", "November", "December" };
    int n, afternoon = -1;
    for (; s && *format; format++) {
        if (isspace((unsigned char)*format)) {
            while (isspace((unsigned char)*s)) s++;
            continue;
        }
        if (*format != '%') {
            if (*s++ != *format) return 0;
            continue;
        }
        switch (*++format) {
            case 'a':
            case 'A': s = word(s, days, 7, &t->tm_wday); break;
            case 'b':
            case 'h':
            case 'B': s = word(s, months, 12, &t->tm_mon); break;
            case 'd':
            case 'e': s = number(s, 2, 1, 31, &t->tm_mday); break;
            case 'H':
            case 'k': s = number(s, 2, 0, 23, &t->tm_hour); break;
            case 'I':
            case 'l': s = number(s, 2, 1, 12, &t->tm_hour); break;
            case 'M': s = number(s, 2, 0, 59, &t->tm_min); break;
            case 'S': s = number(s, 2, 0, 60, &t->tm_sec); break;
            case 'j': s = number(s, 3, 1, 366, &n); if (s) t->tm_yday = n - 1; break;
            case 'm': s = number(s, 2, 1, 12, &n); if (s) t->tm_mon = n - 1; break;
            case 'Y': s = number(s, 4, 0, 9999, &n); if (s) t->tm_year = n - 1900; break;
            case 'y': s = number(s, 2, 0, 99, &n); if (s) t->tm_year = n < 69 ? n + 100 : n; break;
            case 'D': s = strptime(s, "%m/%d/%y", t); break;
            case 'F': s = strptime(s, "%Y-%m-%d", t); break;
            case 'R': s = strptime(s, "%H:%M", t); break;
            case 'T': s = strptime(s, "%H:%M:%S", t); break;
            case 'p':
                afternoon = strncasecmp(s, "pm", 2) == 0;
                if (!afternoon && strncasecmp(s, "am", 2) != 0) return 0;
                s += 2;
                break;
            case 's': {
                char *end;
                const time_t when = strtol(s, &end, 10);
                if (end == s) return 0;
                *t = *localtime(&when);
                s = end;
                break;
            }
            case 'Z': while (isalpha((unsigned char)*s)) s++; break;    /* there are no zones */
            case 'n':
            case 't': while (isspace((unsigned char)*s)) s++; break;
            case '%': if (*s++ != '%') return 0; break;
            default: return 0;
        }
    }
    if (s && afternoon >= 0) t->tm_hour = t->tm_hour % 12 + 12 * afternoon;
    return (char *)s;
}

/* As in Linux options can follow the names: "ls dir -l". Ours stops at the first name, so move
   the options to the front */
int rd_getopt_long(int argc, char *const *argv, const char *options, const struct option *longer,
                   int *index)
{
    const int stop = *options == '+';
    if (optind == 0 && !stop && argc > 1) {
        char **list = (char **)argv, **names = malloc(argc * sizeof *names);
        int count = 1, name_count = 0, i = 1;
        for (; names && i < argc; i++) {
            char *s = list[i];
            if (strcmp(s, "--") == 0) {
                list[count++] = s;
                i++;
                break;
            }
            if (s[0] != '-' || !s[1]) {
                names[name_count++] = s;
                continue;
            }
            list[count++] = s;
            int value = 0;                          /* is the next word part of it? */
            if (s[1] == '-') {
                const size_t n = strcspn(s + 2, "=");
                for (const struct option *o = longer; o && o->name && !s[n + 2]; o++)
                    if (strncmp(o->name, s + 2, n) == 0) {
                        value = o->has_arg == required_argument;
                        if (!o->name[n]) break;
                    }
            } else for (const char *c = s + 1; *c; c++) {
                const char *known = *c == ':' ? 0 : strchr(options, *c);
                if (!known || known[1] != ':') continue;
                value = known[2] != ':' && !c[1];
                break;
            }
            if (value && i + 1 < argc) list[count++] = list[++i];
        }
        if (names) {
            /* what follows -- is already in its place */
            memcpy(list + count, names, name_count * sizeof *names);
            free(names);
        }
    }
    return getopt_long(argc, argv, options + stop, longer, index);
}

/* ---- Start ---- */

/* These have only names of files as arguments, so \ is a slash */
static const char only_files[] = " basename cat chmod cksum cmp comm cp diff dirname dos2unix du"
    " expand head ls md5sum mkdir mv nl readlink realpath rev rm rmdir sha1sum sha256sum split"
    " strings tac tail tee touch tree truncate unexpand uniq unix2dos wc ";

/* Arguments of COMMAND.COM in quotation marks. See libc/start.c */
static char *quoted;
static int quoted_size;
void __quoted_argument(int n)
{
    if (n >= quoted_size) {
        char *more = realloc(quoted, n + 64);
        if (!more) return;
        memset(more + quoted_size, 0, n + 64 - quoted_size);
        quoted = more;
        quoted_size = n + 64;
    }
    quoted[n] = 1;
}

/* A shell of Unix replaces *.txt with the names of the files. COMMAND.COM does not */
static char **expand(int *argc, char **argv)
{
    glob_t g;
    int count = 0, size = *argc + 1;
    char **list = malloc(size * sizeof *list);
    for (int i = 0; list && i < *argc; i++) {
        const int pattern = i > 0 && !(i < quoted_size && quoted[i]) && argv[i][0] != '-'
                            && strpbrk(argv[i], "*?") && glob(argv[i], 0, 0, &g) == 0;
        if (!pattern) {
            list[count++] = argv[i];
            continue;
        }
        size += g.gl_pathc;
        list = realloc(list, size * sizeof *list);
        for (size_t j = 0; list && j < g.gl_pathc; j++) list[count++] = g.gl_pathv[j];
    }
    if (!list) return argv;
    list[count] = 0;
    *argc = count;
    return list;
}

/* "yes | head": the first program has to end before the other one begins, so yes cannot go on
   for ever. This is enough for everybody */
#define YES_SIZE 0x100000
static int yes(int argc, char **argv)
{
    static char text[YES_SIZE];
    size_t used = 0, length = 0;
    for (int i = 1; i < argc; i++) length += strlen(argv[i]) + 1;
    if (length + 3 > YES_SIZE) return 1;
    while (used + length + 3 <= YES_SIZE) {
        for (int i = 1; i < argc; i++)
            used += sprintf(text + used, i + 1 < argc ? "%s " : "%s", argv[i]);
        if (argc == 1) text[used++] = 'y';
        text[used++] = '\r';
        text[used++] = '\n';
    }
    return write(1, text, used) < 0;
}

int main(int argc, char **argv)
{
    int count = 0;
    for (const char *s = __environment; *s; s += strlen(s) + 1) count++;
    environ = malloc((count + 1) * sizeof *environ);
    if (!environ) return 1;
    count = 0;
    for (const char *s = __environment; *s; s += strlen(s) + 1) environ[count++] = (char *)s;
    environ[count] = 0;

    /* A:\DOS\UNIX\LS.COM becomes ls */
    char *name = strdup(last_part(argv[0]));
    name[strcspn(name, ".")] = 0;
    strlwr(name);

    /* Bash and our own execvp() write the name of the program they start to this variable */
    const char *by = rd_getenv("_");
    const size_t n = strlen(name);
    if (!by || strncasecmp(last_part(by), name, n) != 0 || (by[0] && isalnum(last_part(by)[n])))
        argv = expand(&argc, argv);
    argv[0] = name;

    const char *command = name;
    int options = 0;
    if (strcmp(name, "busybox") == 0 && argc > 1) command = argv[1];
    if (is_in(only_files, command))
        for (int i = 1; i < argc; i++) if (argv[i][0] != '-') turn_slashes(argv[i], '\\', '/');
    for (int i = 1; i < argc; i++) if (argv[i][0] == '-' && argv[i][1]) options = 1;
    /* cat -n and others work with lines, only cat alone copies */
    const int lines = options && strcmp(command, "cat") == 0;
    text_in    = lines || !is_in(raw_in, command);
    text_out   = lines || !is_in(raw_out, command);
    text_read  = lines || is_in(" awk bc diff patch ", command);
    text_write = strcmp(command, "patch") == 0;
    __set_text(stdin, text_in ? TEXT_UNIX : TEXT_NONE);
    __set_text(stdout, text_out || isatty(1) ? TEXT_UNIX : TEXT_NONE);
    __set_text(stderr, TEXT_UNIX);
    if (strcmp(name, "yes") == 0 && !isatty(1) && !options) return yes(argc, argv);
    return busybox_start(argc, argv);
}
