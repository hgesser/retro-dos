// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// os_retrodos.c: everything Vim wants from the system: screen, keyboard, files, programs.
// It takes the place of os_unix.c and os_win32.c

#include "vim.h"
#include <keyboard.h>
#include <screen.h>
#include "../../../kernel/cp437.h"
#include "keys.h"

// ---- Characters ----

// Vim asks this for the character set of the system. Inside of Vim it is UTF-8
char *nl_langinfo(int)
{
    return "utf-8";
}

// CP437 to UTF-8. to needs three times the length, returns the new one
static size_t from_dos(const char *from, size_t n, char_u *to)
{
    size_t length = 0;
    while (n-- > 0) length += utf_char2bytes(cp437_to_unicode(*from++), to + length);
    return length;
}

// A text in allocated memory that can be in CP437: what programs write, and scripts. Text in
// UTF-8 stays as it is
char_u *vim_retro_from_dos(char_u *text, int *length)
{
    size_t n = length ? (size_t)*length : STRLEN(text);
    if (utf_valid_string(text, text + n)) return text;
    char_u *new = alloc(3 * n + 1);
    if (!new) return text;
    n = from_dos((char *)text, n, new);
    new[n] = NUL;
    if (length) *length = n;
    vim_free(text);
    return new;
}

// UTF-8 to CP437, never longer. What does not exist there becomes the character 1, which
// no name of a file contains
static void to_dos(const char_u *from, char *to)
{
    while (*from) {
        int n = utf_ptr2len((char_u *)from), c = utf_ptr2char((char_u *)from);
        if (*from < 0x80 || n == 1) *to++ = *from;
        else {
            c = cp437_from_unicode(c);
            *to++ = c ? c : 1;
        }
        from += n;
    }
    *to = 0;
}

// For the C library and the system. Stays valid until the function was called 8 times more
char *vim_retro_name(const void *name)
{
    static char *names[8];
    static unsigned next;
    const char_u *s = name;
    while (s && *s && *s < 0x80) s++;
    if (!s || !*s) return (char *)name;             // only ASCII
    char **to = &names[next++ % 8];
    free(*to);
    *to = malloc(strlen(name) + 1);
    if (!*to) return "\1";
    to_dos(name, *to);
    return *to;
}

// Names in brackets are the functions of the C library and not the macros of os_retrodos.h
struct dirent *vim_retro_readdir(DIR *dir)
{
    static struct dirent entry;
    struct dirent *e = (readdir)(dir);
    if (!e) return NULL;
    char_u name[3 * sizeof e->d_name];
    name[from_dos(e->d_name, strlen(e->d_name), name)] = NUL;
    vim_strncpy((char_u *)entry.d_name, name, sizeof entry.d_name - 1);
    return &entry;
}

char *vim_retro_getcwd(char *buf, size_t size)
{
    char dir[PATH_SIZE + 3];
    char_u name[3 * sizeof dir];
    if (!(getcwd)(dir, sizeof dir)) return NULL;
    size_t n = from_dos(dir, strlen(dir), name);
    if (n >= size) return NULL;
    memcpy(buf, name, n);
    buf[n] = 0;
    return buf;
}

int vim_retro_is_ascii(long from, long to)
{
    for (; from <= to; from++)
        for (char_u *s = ml_get(from); *s; s++)
            if (*s >= 0x80) return FALSE;
    return TRUE;
}

// The names of the files come from COMMAND.COM. main() of Vim has another name here, see
// build.mk
int vim_main(int argc, char **argv);

int main(int argc, char **argv)
{
    for (int i = 0; i < argc; i++)
        argv[i] = (char *)vim_retro_from_dos((char_u *)strdup(argv[i]), NULL);
    return vim_main(argc, argv);
}

// ---- Screen ----

static uint16_t before[SCREEN_HEIGHT][SCREEN_WIDTH];    // as it was when Vim started
static int      cursor_before = -1;
int newline_on_exit;

// What the screen shows for a character of Unicode. The text keeps the real one
static int on_screen(int c)
{
    static const struct {
        unsigned short code;
        unsigned char  similar;
    } others[] = {
        { 0x00AD, '-' },  { 0x03B2, 0xE1 }, { 0x03BC, 0xE6 }, { 0x2018, '\'' }, { 0x2019, '\'' },
        { 0x201A, ',' },  { 0x201B, '\'' }, { 0x201C, '"' },  { 0x201D, '"' },  { 0x201E, '"' },
        { 0x201F, '"' },  { 0x2022, 0xF9 }, { 0x2026, '.' },  { 0x202F, 0xFF }, { 0x2039, '<' },
        { 0x203A, '>' },  { 0x2190, '<' },  { 0x2191, '^' },  { 0x2192, '>' },  { 0x2193, 'v' },
        { 0x2212, '-' },  { 0x2713, 0xFB }, { 0x1E9E, 0xE1 },
    };
    static const char letters[] =                   // 00C0h to 017Fh without accents
        "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy"
        "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlL"
        "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
    int known = cp437_from_unicode(c);
    if (known) return known;
    if (c >= 0x2010 && c <= 0x2015) return '-';
    if (c >= 0xC0 && c < 0x180) return letters[c - 0xC0];
    for (unsigned i = 0; i < sizeof others / sizeof *others; i++)
        if (others[i].code == c) return others[i].similar;
    return '?';
}

// A line end moves the cursor only down, but Vim expects it at the left, too
void mch_write(char_u *s, int len)
{
    static char_u rest[8];                          // beginning of a character
    static int rest_len;
    char buf[1024];
    int n = 0;
    while (len > 0) {
        if (n > (int)sizeof buf - 2) {
            write(1, buf, n);
            n = 0;
        }
        if (*s < 0x80) {
            if (*s == '\n') buf[n++] = '\r';
            buf[n++] = *s++;
            len--;
            rest_len = 0;
            continue;
        }
        rest[rest_len++] = *s++;
        len--;
        int size = utf_ptr2len_len(rest, rest_len);
        if (size > rest_len) continue;
        int c = utf_ptr2char(rest);
        if (size == 1) buf[n++] = '?';              // not UTF-8
        else if (!utf_iscomposing(c)) {             // no room for accents of their own
            int shown = on_screen(c);
            buf[n++] = shown;
            if (utf_char2cells(c) == 2) buf[n++] = shown;
        }
        rest_len = 0;
    }
    if (n > 0) write(1, buf, n);
}

int mch_check_win(int, char **)
{
    return isatty(1) ? OK : FAIL;
}

int mch_get_shellsize(void)
{
    Rows    = SCREEN_HEIGHT;
    Columns = SCREEN_WIDTH;
    return OK;
}

void mch_set_shellsize(void) { }
void mch_new_shellsize(void) { }

void mch_calc_cell_size(struct cellsize *size)
{
    size->cs_xpixel = 8;
    size->cs_ypixel = 16;
}

// There is always raw mode. The first time the screen still shows what was before Vim
void mch_settmode(tmode_T mode)
{
    if (mode == TMODE_RAW && cursor_before < 0 && isatty(1))
        cursor_before = screen_read(before);
}

static void show_screen_before(void)
{
    memcpy(screen, before, sizeof screen);
    screen_cursor(cursor_before & 0xFF, cursor_before >> 8, 1);
    screen_update();
    screen_leave();
}

// The screen has no title, and there is no mouse
int  mch_can_restore_title(void)            { return FALSE; }
int  mch_can_restore_icon(void)             { return FALSE; }
void mch_settitle(char_u *, char_u *)       { }
void mch_restore_title(int)                 { }
void mch_setmouse(int)                      { }

// ---- Keyboard ----

static int from_pipe = -1;                  // the keys come from a file: 0 or 1

int mch_input_isatty(void)
{
    return isatty(0) ? TRUE : FALSE;
}

// Vim calls this when it has read a text from handle 0. From now on it is the keyboard
int vim_retro_dup(int)
{
    from_pipe = 0;
    return (int64_t)bdos_call2(0x46, HANDLE_IN, HANDLE_IN) < 0 ? -1 : 0;
}

static int is_pipe(void)
{
    if (from_pipe < 0) from_pipe = !isatty(0);
    return from_pipe;
}

// Letter for a scan code, 0 = not a special key. With Ctrl or Alt the codes are others
static int special_key(int scan)
{
    static const struct {
        unsigned char plain, ctrl, letter;
    } keys[] = {
        { 0x48, 0x8D, 'u' }, { 0x50, 0x91, 'd' }, { 0x4B, 0x73, 'l' }, { 0x4D, 0x74, 'r' },
        { 0x47, 0x77, 'h' }, { 0x4F, 0x75, 'e' }, { 0x49, 0x84, 'p' }, { 0x51, 0x76, 'n' },
        { 0x52, 0x92, 'i' }, { 0x53, 0x93, 'x' }, { 0x85, 0x89, 'A' }, { 0x86, 0x8A, 'B' },
        { 0x87, 0x8B, 'A' }, { 0x88, 0x8C, 'B' }, { 0x0F, 0x94, 't' },
    };
    for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++)
        if (scan == keys[i].plain || scan == keys[i].ctrl) return keys[i].letter;
    static const unsigned char functions[] = { 0x3B, 0x54, 0x5E, 0x68 };
    for (unsigned i = 0; i < sizeof functions; i++)
        if (scan >= functions[i] && scan < functions[i] + 10)
            return "1234567890"[scan - functions[i]];
    return 0;
}

// Turn the waiting key into characters for Vim, at most 8
static int translate(char_u *buf)
{
    static const char letters[] = "qwertyuiop\0\0\0\0asdfghjkl\0\0\0\0\0zxcvbnm";
    int shift = key_shift();
    unsigned key = key_read();
    int c = key & 0xFF, scan = key >> 8 & 0xFF;

    if (c == 0 || c == 0xE0) {
        int letter = special_key(scan);
        if (letter == 't') shift = 0;               // is <S-Tab> already
        if (letter) {
            int modifiers = (shift & KEY_SHIFT ? 1 : 0) | (shift & KEY_ALT ? 2 : 0)
                          | (shift & KEY_CTRL ? 4 : 0);
            return modifiers ? sprintf((char *)buf, KEY_LEAD "%c;%d~", letter, modifiers + 1)
                             : sprintf((char *)buf, KEY_LEAD "%c~", letter);
        }
        if (scan >= 0x10 && scan < 0x10 + (int)sizeof letters - 1 && letters[scan - 0x10]) {
            buf[0] = ESC;                           // Alt and a letter, as in other terminals
            buf[1] = letters[scan - 0x10];
            return 2;
        }
        if (scan >= 0x78 && scan <= 0x81) {
            buf[0] = ESC;
            buf[1] = "1234567890"[scan - 0x78];
            return 2;
        }
        if (c == 0) return 0;
    }
    if (c == Ctrl_C && ctrl_c_interrupts) got_int = TRUE;
    return utf_char2bytes(c < 0x80 ? c : (int)cp437_to_unicode(c), buf);
}

// Wait for a key, at most so many milliseconds, -1 = for ever
static int wait_key(long msec)
{
    long start = clock();
    while (!key_ready())
        if (msec >= 0 && (clock() - start) * 10 >= msec) return FALSE;
    return TRUE;
}

int mch_char_avail(void)
{
    return is_pipe() ? TRUE : key_ready();
}

int mch_inchar(char_u *buf, int maxlen, long wtime, int)
{
    if (is_pipe()) {
        char keys[256];
        int n = read(0, keys, maxlen / 3 < (int)sizeof keys ? maxlen / 3 : (int)sizeof keys);
        if (n <= 0) read_error_exit();              // the commands end without :q
        return from_dos(keys, n, buf);
    }
    for (;;) {
        if (wtime >= 0) {
            if (!wait_key(wtime)) return 0;
        } else if (!wait_key(p_ut)) {
            // Nothing typed for some time: let Vim write the swap file
            if (trigger_cursorhold() && maxlen >= 3) {
                buf[0] = K_SPECIAL;
                buf[1] = KS_EXTRA;
                buf[2] = (int)KE_CURSORHOLD;
                return 3;
            }
            before_blocking();
            wait_key(-1);
        }
        int n = 0;
        do {
            n += translate(buf + n);
        } while (n + 8 <= maxlen && key_ready());
        if (n > 0) return n;
        if (wtime >= 0) return 0;
    }
}

// A search may take only so long, for example for colors. Nothing interrupts a program here,
// so mch_breakcheck() looks at the clock. Searches call it again and again
static volatile sig_atomic_t timeout;
static clock_t timeout_at;                  // 0 = no limit

volatile sig_atomic_t *start_timeout(long msec)
{
    timeout    = msec <= 0;
    timeout_at = clock() + msec / 10 + 1;
    return &timeout;
}

void stop_timeout(void)
{
    timeout = timeout_at = 0;
}

// Was Ctrl-C pressed while Vim is busy?
void mch_breakcheck(int force)
{
    if (timeout_at && clock() > timeout_at) timeout = 1;
    if ((ctrl_c_interrupts || force) && !is_pipe() && key_break()) got_int = TRUE;
}

void mch_delay(long msec, int flags)
{
    if (flags & MCH_DELAY_IGNOREINPUT) usleep(msec * 1000);
    else                               wait_key(msec);
}

// ---- Start and end ----

// Vim reads the names of the variables here when it completes them
char **environ;
extern const char *__environment;           // from nls.h

void mch_early_init(void)
{
    static char *list[200];
    int n = 0;
    for (const char *e = __environment; *e && n < 199; e += strlen(e) + 1)
        list[n++] = strdup(e);
    environ = list;
}

static int chdir_dos(const char *path);
static char directory[PATH_SIZE + 3];      // DOS has only one for all programs

void mch_init(void)
{
    if (!(getcwd)(directory, sizeof directory)) directory[0] = 0;
    Columns = SCREEN_WIDTH;
    Rows    = SCREEN_HEIGHT;
    out_flush();
}

void mch_exit(int r)
{
    exiting = TRUE;
    stoptermcap();
    settmode(TMODE_COOK);
    if (full_screen) cursor_on();
    out_flush();
    if (full_screen && cursor_before >= 0 && !silent_mode) show_screen_before();
    ml_close_all(TRUE);                     // removes the swap files
    if (*directory) chdir_dos(directory);     // ":cd" is only for Vim
    exit(r);
}

// There is only one program at a time, so this starts another COMMAND.COM
void mch_suspend(void)
{
    suspend_shell();
}

long_u mch_total_mem(int)
{
    return coreleft() / 1024;               // in KB, as Vim wants it
}

int mch_get_random(char_u *buf, int len)
{
    return bdos_call2(0x116, (uint64_t)buf, len) == 0 ? OK : FAIL;
}

long mch_get_pid(void)
{
    return getpid();
}

int mch_get_user_name(char_u *s, int len)
{
    vim_strncpy(s, (char_u *)"", len - 1);
    return FAIL;
}

void mch_get_host_name(char_u *s, int len)
{
    vim_strncpy(s, (char_u *)"retro-dos", len - 1);
}

// Without HOME it is the main directory of the first drive from C: on that has _vimrc.
// A: forgets everything
static char_u *home(void)
{
    static char dir[] = "?:\\";
    char name[] = "?:\\_vimrc";
    if (dir[0] != '?') return (char_u *)dir;
    for (char drive = 'c'; drive <= 'z'; drive++) {
        name[0] = drive;
        if (access(name, 0) == 0) {
            dir[0] = drive;
            return (char_u *)dir;
        }
    }
    dir[0] = access("c:\\", 0) == 0 ? 'c' : 'a';
    return (char_u *)dir;
}

char_u *mch_getenv(char_u *name)
{
    static char_u *values[8];                       // those with special characters
    static unsigned next;
    char *value = getenv((char *)name);
    if (value && *value) {
        if (utf_valid_string((char_u *)value, NULL)) return (char_u *)value;
        char_u **to = &values[next++ % 8];
        vim_free(*to);
        *to = vim_retro_from_dos(vim_strsave((char_u *)value), NULL);
        return *to;
    }
    if (STRCMP(name, "HOME") == 0)             return home();
    if (STRCMP(name, "TERM") == 0)             return (char_u *)"retrodos";
    if (STRCMP(name, "COLORFGBG") == 0)        return (char_u *)"7;0";  // light on black
    if (STRCMP(name, "SHELL") == 0)            return mch_getenv((char_u *)"COMSPEC");
    if (STRCMP(name, "COMSPEC") == 0)          return (char_u *)"a:\\dos\\command.com";
    return NULL;
}

// ---- Other programs ----

// With 'shell' being COMMAND.COM this is system()
int mch_call_shell(char_u *cmd, int options)
{
    int mode = cur_tmode;
    out_flush();
    if (options & SHELL_COOKED) settmode(TMODE_COOK);
    int result = system(cmd ? vim_retro_name(cmd) : "");
    if (result && !(options & SHELL_SILENT) && !emsg_silent) {
        msg_putchar('\n');
        msg_outnum(result);
        msg_puts(_(" returned\n"));
    }
    if (mode == TMODE_RAW) settmode(TMODE_RAW);
    return result;
}

// The same with a list of words, for system(). The output goes through a file
char_u *mch_get_cmd_output_direct(char **argv, char_u *infile, int flags, int *ret_len)
{
    garray_T line;
    ga_init2(&line, 1, 200);
    for (; *argv; argv++) {
        int quote = **argv == 0 || strpbrk(*argv, " \t");
        if (quote) ga_append(&line, '"');
        ga_concat(&line, (char_u *)*argv);
        if (quote) ga_append(&line, '"');
        if (argv[1]) ga_append(&line, ' ');
    }
    ga_append(&line, NUL);
    char_u *output = get_cmd_output(line.ga_data, infile, flags, ret_len);
    ga_clear(&line);
    return output;
}

static int is_program(const char *name, char *found)
{
    static const char *const ends[] = { "", ".com", ".exe", ".bat" };
    const char *last = strrchr(name, '.');
    int complete = last && !strpbrk(last, "\\/")
                   && (!stricmp(last, ".com") || !stricmp(last, ".exe") || !stricmp(last, ".bat"));
    for (int i = complete ? 0 : 1; i < (complete ? 1 : 4); i++) {
        vim_snprintf(found, MAXPATHL, "%s%s", name, ends[i]);
        if (access(found, 0) == 0 && !mch_isdir((char_u *)found)) return TRUE;
    }
    return FALSE;
}

int mch_can_exe(char_u *name, char_u **path, int use_path)
{
    char found[MAXPATHL], try[MAXPATHL];
    int ok = is_program((char *)name, found);
    if (!ok && use_path && !strpbrk((char *)name, "\\/:")) {
        const char *s = (char *)mch_getenv((char_u *)"PATH");
        while (!ok && s && *s) {
            size_t n = strcspn(s, ";");
            vim_snprintf(try, sizeof try, "%.*s\\%s", (int)n, s, (char *)name);
            ok = is_program(try, found);
            s += n;
            if (*s) s++;
        }
    }
    if (ok && path) *path = FullName_save((char_u *)found, FALSE);
    return ok;
}

// ---- Files and directories ----

int vim_retro_remove(const char *name)
{
    // Vim has asked whether a write-protected file may be changed
    return remove(vim_retro_name(name));
}

// chdir() of DOS stays on the current drive
int vim_retro_chdir(const char *path)
{
    return chdir_dos(vim_retro_name(path));
}

static int chdir_dos(const char *path)
{
    char full[PATH_SIZE + 3];
    if (bdos_call2(0x60, (uint64_t)path, (uint64_t)full) != 0) return -1;
    if (chdir(full) != 0) return -1;
    if (full[1] == ':') setdisk(TOUPPER_ASC(full[0]) - 'A');
    return 0;
}

int mch_dirname(char_u *buf, int len)
{
    return vim_retro_getcwd((char *)buf, len) ? OK : FAIL;
}

int mch_isFullName(char_u *name)
{
    return ASCII_ISALPHA(name[0]) && name[1] == ':' && (name[2] == '\\' || name[2] == '/');
}

int mch_FullName(char_u *name, char_u *buf, int len, int force)
{
    char full[PATH_SIZE + 3];
    if (force || !mch_isFullName(name)) {
        if (*name == NUL) return mch_dirname(buf, len);
        if (bdos_call2(0x60, (uint64_t)vim_retro_name(name), (uint64_t)full) != 0) {
            vim_strncpy(buf, name, len - 1);
            return FAIL;
        }
        char_u long_name[3 * sizeof full];
        long_name[from_dos(full, strlen(full), long_name)] = NUL;
        vim_strncpy(buf, long_name, len - 1);
    } else {
        vim_strncpy(buf, name, len - 1);
    }
    slash_adjust(buf);
    return OK;
}

// One kind of slash everywhere, 'shellslash' tells which. Not in URLs
void slash_adjust(char_u *p)
{
    if (path_with_url(p)) return;
    for (; *p; p++)
        if (*p == psepcN) *p = psepc;
}

// Large and small letters as on the disk
void fname_case(char_u *name, int)
{
    struct ffblk f;
    char_u *tail = gettail(name);
    if (*tail == NUL || vim_strpbrk(tail, (char_u *)"*?") != NULL) return;
    if (findfirst(vim_retro_name(name), &f, FA_DIREC | FA_HIDDEN) != 0) return;
    char_u found[3 * sizeof f.ff_name];
    found[from_dos(f.ff_name, strlen(f.ff_name), found)] = NUL;
    if (STRLEN(found) == STRLEN(tail) && MB_STRICMP(found, tail) == 0) STRCPY(tail, found);
}

// Permissions of Unix made from the attributes
long mch_getperm(char_u *name)
{
    struct stat s;
    if (stat((char *)name, &s) != 0) return -1;
    int64_t attr = S_ISCHR(s.st_mode) ? 0 : bdos_call(0x43, (uint64_t)vim_retro_name(name));
    return s.st_mode | (attr >= 0 && attr & FA_RDONLY ? 0444 : 0666);
}

static int change_attr(char_u *name, int set, int clear)
{
    int64_t attr = bdos_call(0x43, (uint64_t)vim_retro_name(name));
    if (attr < 0) return FAIL;
    attr &= FA_RDONLY | FA_HIDDEN | FA_SYSTEM | FA_ARCH;
    int wanted = (attr | set) & ~clear;
    return wanted == attr || setattr(vim_retro_name(name), wanted) == 0 ? OK : FAIL;
}

int mch_setperm(char_u *name, long perm)
{
    return change_attr(name, perm & 0222 ? 0 : FA_RDONLY, perm & 0222 ? FA_RDONLY : 0);
}

void mch_hide(char_u *name)
{
    change_attr(name, FA_HIDDEN, 0);
}

int mch_isdir(char_u *name)
{
    struct stat s;
    return *name != NUL && stat((char *)name, &s) == 0 && S_ISDIR(s.st_mode);
}

int mch_isrealdir(char_u *name)
{
    return mch_isdir(name);
}

int mch_nodetype(char_u *name)
{
    struct stat s;
    if (stat((char *)name, &s) != 0) return NODE_NORMAL;
    return S_ISCHR(s.st_mode) ? NODE_WRITABLE : NODE_NORMAL;
}

// ---- Wildcards ----

int mch_has_exp_wildcard(char_u *p)
{
    for (; *p; MB_PTR_ADV(p))
        if (vim_strchr((char_u *)"?*[", *p) != NULL || (*p == '~' && p[1] != NUL)) return TRUE;
    return FALSE;
}

int mch_has_wildcard(char_u *p)
{
    for (; *p; MB_PTR_ADV(p))
        if (vim_strchr((char_u *)"?*$[`", *p) != NULL || (*p == '~' && p[1] != NUL)) return TRUE;
    return FALSE;
}

static int compare_names(const void *a, const void *b)
{
    return pathcmp(*(char **)a, *(char **)b, -1);
}

static int is_separator(int c)
{
    return c == '\\' || c == '/';
}

// Everything in the directory "path"[0 to dir] that matches the next part of the path. After
// "**" also in the directories below
static void expand_part(garray_T *found, const char_u *path, size_t dir, int flags, int depth)
{
    // In this part \( \| and \) belong to a pattern, :helpgrep looks for *.\(txt\|??x\)
    const char_u *end = path + dir;
    while (*end && !is_separator(*end)) {
        end++;
        while (*end == '\\' && end[1] && vim_strchr((char_u *)"(|)", end[1])) end += 2;
    }

    ui_breakcheck();
    if (got_int || depth > 50) return;

    char_u *full = alloc(2 * MAXPATHL);
    char_u *pattern = file_pat_to_reg_pat((char_u *)path + dir, (char_u *)end, NULL, FALSE);
    if (!full || !pattern) goto done;
    int all_below = STRNCMP(path + dir, "**", 2) == 0;

    regmatch_T match = { .rm_ic = TRUE };
    if (flags & (EW_NOERROR | EW_NOTWILD)) ++emsg_silent;
    match.regprog = vim_regcomp(pattern, RE_MAGIC);
    if (flags & (EW_NOERROR | EW_NOTWILD)) --emsg_silent;
    if (!match.regprog) goto done;

    vim_strncpy(full, (char_u *)path, dir);
    if (all_below && end - path - dir == 2 && *end) {       // "**\" is also no directory
        vim_snprintf((char *)full + dir, 2 * MAXPATHL - dir, "%s", end + 1);
        expand_part(found, full, dir, flags, depth + 1);
        full[dir] = NUL;
    }
    DIR *d = opendir(dir ? (char *)full : ".");
    struct dirent *entry;
    while (d && !got_int && (entry = readdir(d))) {
        const char *name = entry->d_name;
        // Names with a dot at the beginning only if asked for, such as swap files
        if (name[0] == '.' && path[dir] != '.'
                && (!(flags & EW_DODOT) || !name[1] || (name[1] == '.' && !name[2]))) continue;
        if (!vim_regexec(&match, (char_u *)name, 0)) continue;
        size_t n = dir + vim_snprintf((char *)full + dir, 2 * MAXPATHL - dir, "%s", name);
        if (n + STRLEN(end) + 4 >= MAXPATHL) continue;
        if (all_below && mch_isdir(full)) {
            vim_snprintf((char *)full + n, 2 * MAXPATHL - n, "\\**%s", end);
            expand_part(found, full, n + 1, flags, depth + 1);
        }
        STRCPY(full + n, end);
        if (mch_has_exp_wildcard((char_u *)end))    expand_part(found, full, n + 1, flags, depth + 1);
        else if (mch_getperm(full) >= 0)            addfile(found, full, flags);
    }
    if (d) closedir(d);
    vim_regfree(match.regprog);
done:
    vim_free(pattern);
    vim_free(full);
}

int mch_expandpath(garray_T *found, char_u *path, int flags)
{
    int start = found->ga_len;
    size_t dir = 0;                 // the first part with a wildcard begins here
    for (size_t i = 0; path[i]; i++) {
        if (is_separator(path[i]) || (i == 1 && path[i] == ':')) dir = i + 1;
        else if (vim_strchr((char_u *)"?*[~", path[i]) != NULL) break;
    }
    expand_part(found, path, dir, flags, 0);
    int count = found->ga_len - start;
    if (count > 1 && !got_int)
        qsort((char_u **)found->ga_data + start, count, sizeof(char_u *), compare_names);
    return count;
}
