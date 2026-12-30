// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// dos.c: int 21h, the functions of MS-DOS
//
// Many have the same number in our BDOS. The rest of the work is translating:
// segment and offset become an address, texts end with 0 instead of '$', and
// errors are reported with the carry flag and a positive number in AX

#include <libintl.h>
#include <nls.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>
#include "util.h"
#include "x86.h"

#define CODE_PAGE     437

// Segment with data of DOS. Programs know some places in it. The rest is 0
#define DOS_SEGMENT 0xE000
#define DOS_TABLES  0x026           // before that: the first memory block
#define FILES_COUNT 40              // as set by FILES in CONFIG.SYS
#define DRIVES      26
#define UPPER_AREA  0x08C           // memory above 640 KB, FFFFh = none
#define NO_DBCS     0x100           // no characters of two bytes
#define IN_DOS      0x321           // 1 byte, always 0
#define UPPER_TABLE 0x400           // 80h to FFh in upper case
#define FILE_TABLE  0x500           // characters in file names
#define ORDER_TABLE 0x600           // order when sorting
#define OPEN_FILES  0x800           // table, for programs that count entries
#define OPEN_FCBS   0x820
#define DEVICE_RETURN 0x840         // RETF, the routines of the driver NUL
#define CASE_MAP    0x500           // in the BIOS segment: does nothing

// We claim to be MS-DOS 6.22. Some programs only run with their own version,
// "set DOSVER=5.0" changes it
static int version_major = 6, version_minor = 22;

static uint16_t dta_segment, dta_offset;    // results of a search
static int      dta_set = 0;
static int      last_error = 0;
static unsigned exit_code = 0;              // of the last program
static int      child_break = 0;            // Ctrl-C has ended it
static int      break_check = 1, verify = 0;

static int scan_waiting = -1;       // second half of a special key

// ---- Helper functions ----

static uint8_t *pointer(int segment, int offset)
{
    return address(cpu.s[segment], cpu.r[offset].x);
}

// Path from the program, it ends with 0
static const char *path_at(char *dst, int segment, int offset)
{
    char src[PATH_SIZE];
    copy_text(src, (const char *)pointer(segment, offset), PATH_SIZE);
    dos_path(dst, src);
    return dst;
}

static int fail(int error)
{
    last_error = error;
    cpu.r[AX].x = error;
    set_carry(1);
    return 0;
}

// Result of a BDOS function: an error, or a value for AX
static int result(int64_t r)
{
    if (r == ERR_BREAK) return control_c();
    if (r < 0) return fail(dos_error(r));
    cpu.r[AX].x = r;
    set_carry(0);
    return 0;
}

// The same if AX has no meaning
static int done(int64_t r)
{
    unsigned ax = cpu.r[AX].x;
    int end = result(r);
    if (r >= 0) cpu.r[AX].x = ax;
    return end;
}

static int dos_result(int error)            // already a number of MS-DOS
{
    if (error) return fail(error);
    set_carry(0);
    return 0;
}

// Ends the program. COMMAND.COM of MS-DOS enters itself as the program that
// started it. Then it is not over, but goes on where it wants to
int end_program(int code)
{
    if (read16(psp, PSP_PARENT) != psp) finish(code & 0xFF);
    exit_code = code;
    for (int i = 0; i < 6; i++)             // int 22h to 24h
        write16(0, 0x22 * 4 + 2 * i, read16(psp, PSP_END + 2 * i));
    cpu.ip    = read16(psp, PSP_END);
    cpu_segment(CS, read16(psp, PSP_END + 2));
    cpu.interrupt = 1;
    return 1;
}

static int old_result(int error)            // functions of DOS 1 report in AL
{
    AL = error ? 0xFF : 0;
    if (error) last_error = error;          // function 59h tells more
    return 0;
}

static uint8_t *dta(void)
{
    if (!dta_set) return address(psp, PSP_TAIL);
    return address(dta_segment, dta_offset);
}

// ---- Keyboard and screen ----

// Is a character waiting at handle 0?
static int input_ready(void)
{
    unsigned key;
    if (scan_waiting >= 0 || !handle_is_console(0)) return 1;
    return key_waiting(&key);
}

// Next character to *c. 0 = OK, 1 = nothing there yet
static int input(char *c)
{
    unsigned key;
    if (scan_waiting >= 0) {
        *c = scan_waiting;
        scan_waiting = -1;
        return 0;
    }
    if (!handle_is_console(0)) {
        if (handle_read(0, c, 1) != 1) *c = CTRL_Z;
        return 0;
    }
    if (!key_waiting(&key)) return 1;
    key_take();
    *c = key;
    if (*c == 0) scan_waiting = key >> 8;
    return 0;
}

static int read_character(int echo, int check)      // functions 1, 7 and 8
{
    char c;
    if (input(&c)) return retry();
    if (c == CTRL_C && check) return control_c();
    AL = c;
    if (echo) handle_write(1, &c, 1);
    return 0;
}

static int direct_console(void)                     // function 6
{
    char c = DL;
    if (DL != 0xFF) {
        handle_write(1, &c, 1);
        AL = DL;
        return 0;
    }
    int nothing = !input_ready() || input(&c);
    set_zero(nothing);
    AL = nothing ? 0 : c;
    return 0;
}

// Function 0Ah. The first byte of the buffer tells its size, the second one
// gets the length. The line ends with \r
static int read_line_buffer(void)
{
    uint8_t *buf = pointer(DS, DX);
    uint8_t line[260];
    int room = buf[0], n;
    int64_t r;

    if (room == 0) return 0;
    key_lines();
    video_begin();
    std_begin();
    if (room >= 80 && handle_is_console(0)) {
        // The BDOS takes this for COMMAND.COM and offers earlier lines
        r = bdos_call3(0x3F, HANDLE_IN, (uint64_t)&line[2], 130);
        for (n = 0; n < r && line[2 + n] != '\r'; n++)
            ;
    } else {
        line[0] = room;
        line[1] = 0;
        r = (int64_t)bdos_call(0x0A, (uint64_t)line);
        n = line[1];
    }
    std_end();
    // The BDOS goes to the next line, but DOS stays in this one
    if (r != ERR_BREAK && handle_is_console(1)) out_err("\x1b[A");
    video_end();
    if (r == ERR_BREAK) {
        bdos_call(0x33, BREAK_CLEAR);
        return control_c();
    }
    if (n > room - 1) n = room - 1;
    buf[1] = n;
    memcpy(&buf[2], &line[2], n);
    buf[2 + n] = '\r';
    return 0;
}

static int print_text(void)                         // function 9
{
    const uint8_t *s = pointer(DS, DX);
    unsigned n = 0;
    while (n < 0x10000 && &s[n] < &mem[MEMORY_SIZE] && s[n] != '$') n++;
    AL = '$';
    int64_t r = n ? handle_write(1, s, n) : 0;
    return r == ERR_BREAK ? control_c() : 0;
}

// Function 0Ch: forget typed keys, then another function
static int flush_and_read(void)
{
    static int flushed = 0;             // it may be called again by retry()
    unsigned key;
    if (!flushed) {
        scan_waiting = -1;
        while (handle_is_console(0) && key_waiting(&key)) key_take();
        flushed = 1;
    }
    int end = 0;
    switch (AL) {
        case 0x01: end = read_character(1, 1);  break;
        case 0x06: end = direct_console();      break;
        case 0x07: end = read_character(0, 0);  break;
        case 0x08: end = read_character(0, 1);  break;
        case 0x0A: end = read_line_buffer();    break;
        default:   AL = 0;
    }
    if (!end) flushed = 0;
    return end;
}

// ---- Date, time, country ----

void dos_init(void)
{
    const char *s = getenv("DOSVER");
    if (s && *s >= '1' && *s <= '9') {
        version_major = version_minor = 0;
        for (; *s >= '0' && *s <= '9'; s++)
            version_major = version_major * 10 + *s - '0';
        if (*s == '.' && s[1] >= '0' && s[1] <= '9') {
            version_minor = (s[1] - '0') * 10;
            if (s[2] >= '0' && s[2] <= '9') version_minor += s[2] - '0';
        }
    }
    write16(DOS_SEGMENT, DOS_TABLES - 2, memory_first);
    write16(DOS_SEGMENT, UPPER_AREA, 0xFFFF);
    write16(DOS_SEGMENT, DOS_TABLES + 0x04, OPEN_FILES);
    write16(DOS_SEGMENT, DOS_TABLES + 0x06, DOS_SEGMENT);
    write16(DOS_SEGMENT, DOS_TABLES + 0x10, 512);       // largest block
    write16(DOS_SEGMENT, DOS_TABLES + 0x1A, OPEN_FCBS);
    write16(DOS_SEGMENT, DOS_TABLES + 0x1C, DOS_SEGMENT);
    write8(DOS_SEGMENT, DOS_TABLES + 0x20, DRIVES);
    write8(DOS_SEGMENT, DOS_TABLES + 0x21, DRIVES);     // LASTDRIVE
    // The chain of the device drivers: only NUL, FFFFh = the last one. Its
    // routines do nothing
    write16(DOS_SEGMENT, DOS_TABLES + 0x22, 0xFFFF);
    write16(DOS_SEGMENT, DOS_TABLES + 0x24, 0xFFFF);
    write16(DOS_SEGMENT, DOS_TABLES + 0x26, 0x8004);    // device for characters
    write16(DOS_SEGMENT, DOS_TABLES + 0x28, DEVICE_RETURN);
    write16(DOS_SEGMENT, DOS_TABLES + 0x2A, DEVICE_RETURN);
    memcpy(address(DOS_SEGMENT, DOS_TABLES + 0x2C), "NUL     ", 8);
    write8(DOS_SEGMENT, DEVICE_RETURN, 0xCB);           // RETF
    write16(DOS_SEGMENT, DOS_TABLES + 0x3F, 20);        // BUFFERS
    // Only the header of the tables: no further one, number of entries
    write16(DOS_SEGMENT, OPEN_FILES, 0xFFFF);
    write16(DOS_SEGMENT, OPEN_FILES + 2, 0xFFFF);
    write16(DOS_SEGMENT, OPEN_FILES + 4, FILES_COUNT);
    write16(DOS_SEGMENT, OPEN_FCBS, 0xFFFF);
    write16(DOS_SEGMENT, OPEN_FCBS + 2, 0xFFFF);
    write16(DOS_SEGMENT, OPEN_FCBS + 4, 4);

    // Each of these tables begins with its length
    write16(DOS_SEGMENT, UPPER_TABLE, 128);
    write16(DOS_SEGMENT, ORDER_TABLE, 256);
    for (int i = 0; i < 128; i++)
        write8(DOS_SEGMENT, UPPER_TABLE + 2 + i, (uint8_t)upper(128 + i));
    for (int i = 0; i < 256; i++)
        write8(DOS_SEGMENT, ORDER_TABLE + 2 + i, (uint8_t)upper(i));
    static const uint8_t in_names[] = {
        1, 0, 0xFF, 0, 0, 0x20, 2, 14,          // allowed, forbidden, count
        '.', '"', '/', '\\', '[', ']', ':', '|', '<', '>', '+', '=', ';', ',',
    };
    write16(DOS_SEGMENT, FILE_TABLE, sizeof in_names);
    memcpy(address(DOS_SEGMENT, FILE_TABLE + 2), in_names, sizeof in_names);
}

static void get_date(void)
{
    struct date_time t;
    bdos_call(0x2A, (uint64_t)&t);
    cpu.r[CX].x = t.year;
    DH = t.month;
    DL = t.day;
    AL = t.weekday;
}

static void set_date(void)
{
    struct date_time t = { .year = cpu.r[CX].x, .month = DH, .day = DL };
    AL = (int64_t)bdos_call(0x2B, (uint64_t)&t) == 0 ? 0 : 0xFF;
}

static void get_time(void)
{
    struct date_time t;
    bdos_call(0x2C, (uint64_t)&t);
    CH = t.hour;
    CL = t.minute;
    DH = t.second;
    DL = t.hundredth;
}

static void set_time(void)
{
    struct date_time t = { .hour = CH, .minute = CL, .second = DH,
                           .hundredth = DL };
    AL = (int64_t)bdos_call(0x2D, (uint64_t)&t) == 0 ? 0 : 0xFF;
}

// Fills 34 bytes, returns the number of the country
static int country_info(uint8_t *p)
{
    int german = nls_decimal() == ',';
    memset(p, 0, 34);
    p[0] = german ? 1 : 2;                          // order of a date
    strcpy((char *)&p[2], german ? "EUR" : "$");
    p[7]  = nls_thousands();
    p[9]  = nls_decimal();
    p[11] = german ? '.' : '-';
    p[13] = ':';
    p[15] = german ? 3 : 0;                         // currency after the number
    p[16] = 2;
    p[17] = 1;                                      // 24 hours
    p[18] = CASE_MAP & 0xFF;
    p[19] = CASE_MAP >> 8;
    p[20] = BIOS_SEGMENT & 0xFF;
    p[21] = BIOS_SEGMENT >> 8;
    p[22] = german ? ';' : ',';
    return german ? 49 : 1;
}

static int country(void)                            // function 38h
{
    if (cpu.r[DX].x == 0xFFFF) return done(0);        // setting it: LANG does that
    cpu.r[BX].x = country_info(pointer(DS, DX));
    return result(cpu.r[BX].x);
}

// Function 65h: tables of the country, upper case, answers to questions
static int extended_country(void)
{
    uint8_t *p = pointer(DS, DX), *dst = pointer(ES, DI), info[41];
    unsigned n = 0, table = 0;
    switch (AL) {
        case 0x01:
            info[0] = 1;
            info[1] = sizeof info - 3;
            info[2] = info[4] = info[6] = 0;
            info[3] = country_info(&info[7]);
            info[5] = CODE_PAGE & 0xFF;
            info[6] = CODE_PAGE >> 8;
            n = cpu.r[CX].x < sizeof info ? cpu.r[CX].x : sizeof info;
            memcpy(dst, info, n);
            return result(cpu.r[CX].x = n);
        case 0x02:
        case 0x04: table = UPPER_TABLE;     break;
        case 0x05: table = FILE_TABLE;      break;
        case 0x06: table = ORDER_TABLE;     break;
        case 0x07: table = NO_DBCS;         break;
        case 0x20:
            DL = upper(DL);
            return done(0);
        case 0x21: n = cpu.r[CX].x;           break;
        case 0x22: n = strlen((char *)p);   break;
        case 0x23: {                                // 1 = yes, 0 = no
            char c = nls_answer(DL);
            return result(c == 'y' ? 1 : c == 'n' ? 0 : 2);
        }
        default:   return fail(DOS_FUNCTION);
    }
    if (table) {
        if (cpu.r[CX].x < 5) return fail(DOS_FUNCTION);
        dst[0] = AL;
        dst[1] = table & 0xFF;
        dst[2] = table >> 8;
        dst[3] = DOS_SEGMENT & 0xFF;
        dst[4] = DOS_SEGMENT >> 8;
        return result(cpu.r[CX].x = 5);
    }
    for (; n > 0; n--, p++) *p = upper(*p);
    return done(0);
}

// ---- Drives and paths ----

// Function 36h. Old programs calculate with 16 bits, so we never report more
// than 2 GB
static void free_space(void)
{
    struct drive_info d;
    if ((int64_t)bdos_call2(0x36, DL, (uint64_t)&d) != 0) {
        cpu.r[AX].x = 0xFFFF;
        return;
    }
    unsigned sectors = 1;
    while (sectors < 64 && d.total / 512 / sectors > 65000) sectors *= 2;
    uint64_t total = d.total / 512 / sectors, free = d.free / 512 / sectors;
    cpu.r[AX].x = sectors;
    cpu.r[BX].x = free  > 65000 ? 65000 : free;
    cpu.r[CX].x = 512;
    cpu.r[DX].x = total > 65000 ? 65000 : total;
}

static int current_directory(void)                  // function 47h
{
    char path[PATH_SIZE + 3] = "?:\\", name[PATH_SIZE + 3];
    int drive = DL ? DL - 1 : (int)bdos_call(0x19, 0);
    path[0] = 'A' + drive;
    int64_t r = bdos_call2(0x47, DL, (uint64_t)&path[3]);
    if (r == 0) {
        if (short_path(name, path) != 0) return fail(DOS_DRIVE);
        if (strlen(name) > 3 + 63) return fail(DOS_PATH);
        strcpy((char *)pointer(DS, SI), name + 3);
    }
    return done(r);
}

// Function 5Ah: create a file with a new name in this directory
static int temporary_file(void)
{
    char *path = (char *)pointer(DS, DX);
    int n = strlen(path);
    struct date_time t;
    if (n > PATH_SIZE - 16) return fail(DOS_PATH);
    if (n > 0 && path[n - 1] != '\\' && path[n - 1] != '/') path[n++] = '\\';
    bdos_call(0x2A, (uint64_t)&t);
    uint32_t number = ((t.hour * 60 + t.minute) * 60 + t.second) * 100
                      + t.hundredth;
    for (int i = 0; i < 1000; i++, number++) {
        for (int k = 0; k < 8; k++)
            path[n + k] = 'A' + (number >> 4 * (7 - k) & 15);
        path[n + 8] = 0;
        int64_t r = handle_create(path, cpu.r[CX].x, 1);
        if (r != ERR_EXISTS) return result(r);
    }
    return fail(DOS_ACCESS);
}

static int extended_open(void)                      // function 6Ch
{
    char path[PATH_SIZE];
    path_at(path, DS, SI);
    int exists = device_name(path)
                 || (int64_t)bdos_call(0x43, (uint64_t)path) >= 0;
    int action = exists ? DL & 15 : DL >> 4;
    int64_t r;
    if (action == 0) return fail(exists ? DOS_EXISTS : DOS_NOT_FOUND);
    if (exists && action == 1) {
        r = handle_open(path, BL & 3);
    } else {
        r = handle_create(path, cpu.r[CX].x, 0);
        action = exists ? 3 : 2;
    }
    if (r >= 0) cpu.r[CX].x = action;
    return result(r);
}

static int rename(void)                             // function 56h
{
    char from[PATH_SIZE], to[PATH_SIZE];
    path_at(from, DS, DX);
    path_at(to, ES, DI);
    new_name(to);
    int64_t r = bdos_call2(0x56, (uint64_t)from, (uint64_t)to);
    return r == ERR_EXISTS ? fail(DOS_ACCESS) : done(r);
}

static int attributes(void)                         // function 43h
{
    char path[PATH_SIZE];
    path_at(path, DS, DX);
    if (AL == 0) {
        int64_t attr = bdos_call(0x43, (uint64_t)path);
        if (attr >= 0) cpu.r[CX].x = attr;
        return result(attr);
    }
    if (AL != 1) return fail(DOS_FUNCTION);
    return done(bdos_call2(0x7143, (uint64_t)path, cpu.r[CX].x));
}

// ---- Handles ----

static int seek(void)                               // function 42h
{
    uint32_t offset = (uint32_t)cpu.r[CX].x << 16 | cpu.r[DX].x;
    if (AL > 2) return fail(DOS_FUNCTION);
    int64_t r = handle_seek(cpu.r[BX].x, AL == 0 ? (int64_t)offset
                                               : (int32_t)offset, AL);
    if (r >= 0) cpu.r[DX].x = r >> 16;
    return result(r < 0 ? r : r & 0xFFFF);
}

static int device_control(void)                     // function 44h
{
    unsigned function = AL;
    int info = handle_info(cpu.r[BX].x);
    struct drive_info d;
    switch (function) {
        case 0x00:
        case 0x01:
        case 0x06:
        case 0x07:
            if (info < 0) return fail(DOS_HANDLE);
            if (function == 0) {
                cpu.r[DX].x = info;
                return result(info);
            }
            if (function == 6)                      // can we read?
                AL = !handle_is_console(cpu.r[BX].x) || input_ready() ? 0xFF : 0;
            if (function == 7) AL = 0xFF;
            return done(0);
        case 0x08:                                  // removable? 1 = no
        case 0x09:                                  // network?
        case 0x0E:                                  // several letters?
            if (bdos_call2(0x36, BL, (uint64_t)&d) != 0) return fail(DOS_DRIVE);
            if (function == 8) return result(1);
            if (function == 9) cpu.r[DX].x = 0;
            else               AL = 0;
            return done(0);
        case 0x0A:
            cpu.r[DX].x = 0;
            return done(0);
    }
    return fail(DOS_FUNCTION);
}

static int file_time(void)                          // function 57h
{
    uint16_t date, time;
    if (AL == 1)
        return done(handle_set_time(cpu.r[BX].x, cpu.r[DX].x, cpu.r[CX].x));
    if (AL != 0) return fail(DOS_FUNCTION);
    int64_t r = handle_time(cpu.r[BX].x, &date, &time);
    if (r == 0) {
        cpu.r[DX].x = date;
        cpu.r[CX].x = time;
    }
    return done(r);
}

// ---- Programs and memory ----

static int execute(void)                            // function 4Bh
{
    char path[PATH_SIZE], tail[128];
    path_at(path, DS, DX);
    const unsigned segment = cpu.s[ES], block = cpu.r[BX].x;

    if (AL == 3)
        return dos_result(load_overlay(path, read16(segment, block),
                                       read16(segment, block + 2)));
    if (AL != 0) return fail(DOS_FUNCTION);

    // The new program runs in its own emulator, or directly if it is one of
    // ours. So the memory of both is separate
    unsigned env = read16(segment, block);
    if (env == 0) env = read16(psp, PSP_ENV);
    const uint8_t *p = address(read16(segment, block + 4),
                               read16(segment, block + 2));
    unsigned n = *p++, k = 0;
    while (n > 0 && *p == ' ') p++, n--;
    while (k < n && k < sizeof tail - 1 && p[k] != '\r') {
        tail[k] = p[k];
        k++;
    }
    tail[k] = 0;
    video_begin();
    std_begin();
    int64_t r = run_program(path, tail, (const char *)address(env, 0));
    std_end();
    video_end();
    if (r == 0) exit_code = bdos_call(0x4D, 0) & 0xFF;
    if (exit_code == EXIT_BREAK) {
        exit_code |= 0x100;                 // function 4Dh: ended by Ctrl-C
        bdos_call(0x33, BREAK_CLEAR);
        child_break = is_hooked(0x23);
    }
    return done(r);
}

static int get_memory(void)                         // function 48h
{
    unsigned largest, segment = memory_get(cpu.r[BX].x, psp, &largest);
    if (segment) return result(segment);
    cpu.r[BX].x = largest;
    return fail(DOS_MEMORY);
}

static int change_memory(void)                      // function 4Ah
{
    unsigned largest;
    int error = memory_resize(cpu.s[ES], cpu.r[BX].x, &largest);
    if (error == DOS_MEMORY) cpu.r[BX].x = largest;
    return dos_result(error);
}

// ---- Names in the old format ----

// Function 29h: drive and name from a command line. AL returns 0, 1 = with
// wildcards, FFh = no such drive
static void parse_name(void)
{
    const char *start = (const char *)pointer(DS, SI), *s = start;
    uint8_t *fcb = pointer(ES, DI);
    unsigned options = AL;
    char name[11];
    struct drive_info d;

    if (options & 1)
        while (*s && strchr(" \t:;,=+", *s)) s++;
    else
        while (*s == ' ' || *s == '\t') s++;
    AL = 0;
    if (*s && s[1] == ':') {
        fcb[0] = lower(*s) - 'a' + 1;
        s += 2;
        if (bdos_call2(0x36, fcb[0], (uint64_t)&d) != 0) AL = 0xFF;
    } else if (!(options & 2)) {
        fcb[0] = 0;
    }
    s = split_name(name, s);
    if (name[0] != ' ' || !(options & 4)) memcpy(&fcb[1], name, 8);
    if (name[8] != ' ' || !(options & 8)) memcpy(&fcb[9], &name[8], 3);
    if (AL == 0 && memchr(name, '?', sizeof name)) AL = 1;
    cpu.r[SI].x += s - start;
}

// ---- Which function? ----

static int unsupported(unsigned nr)
{
    static int told = 0;
    // They work with file control blocks as in CP/M
    if (nr == 0x0F || nr == 0x10 || (nr >= 0x14 && nr <= 0x16)
        || (nr >= 0x21 && nr <= 0x28)) {
        if (!told) warn(_("The program uses file functions of DOS 1, they are missing"));
        told = 1;
        AL = 0xFF;
        return 0;
    }
    if (nr < 0x2F) {
        AL = 0;
        return 0;
    }
    if (nr == 0x71) {                       // long names, as DOS 6 answers it
        cpu.r[AX].x = 0x7100;
        set_carry(1);
        return 0;
    }
    return fail(DOS_FUNCTION);
}

int dos_call(void)
{
    char path[PATH_SIZE], name[PATH_SIZE], c;
    unsigned nr = AH;
    int64_t r;

    // In DOS a program inherits int 23h from the one that started it. COMMAND.COM
    // of MS-DOS asks there whether to end a batch file. As the programs have
    // separate emulators, we make up for that afterwards
    if (child_break && nr != 0x4D) {
        child_break = 0;
        return control_c();
    }
    if (is_hooked(0x23) && bdos_call(0x33, BREAK_HANDLE)
        && (nr == 0x02 || nr == 0x09
            || (nr == 0x40 && handle_is_console(cpu.r[BX].x)))) {
        bdos_call(0x33, BREAK_CLEAR);       // Ctrl-C during output
        write_console("^C\r\n", 4);
        return control_c();
    }
    switch (nr) {
        case 0x00: return end_program(0);
        case 0x01: return read_character(1, 1);
        case 0x02:
            c = DL;
            AL = DL;
            return handle_write(1, &c, 1) == ERR_BREAK ? control_c() : 0;
        case 0x03: AL = CTRL_Z;                             return 0;
        case 0x04:                                          // serial port
        case 0x05:                                          return 0;
        case 0x06: return direct_console();
        case 0x07: return read_character(0, 0);
        case 0x08: return read_character(0, 1);
        case 0x09: return print_text();
        case 0x0A: return read_line_buffer();
        case 0x0B: AL = input_ready() ? 0xFF : 0;           return 0;
        case 0x0C: return flush_and_read();
        case 0x0D:                                          return 0;
        case 0x0E:
            bdos_call(0x0E, DL);
            AL = 26;                                        // drives A to Z
            return 0;
        case 0x11:
        case 0x12: return old_result(fcb_find(pointer(DS, DX), dta(),
                                              nr == 0x11));
        case 0x13: return old_result(fcb_delete(pointer(DS, DX)));
        case 0x17: return old_result(fcb_rename(pointer(DS, DX)));
        case 0x1B:                                          // tables of a drive
        case 0x1C:
        case 0x1F:
        case 0x32: AL = 0xFF;                               return 0;
        case 0x19: AL = bdos_call(0x19, 0);                 return 0;
        case 0x1A:
            dta_segment = cpu.s[DS];
            dta_offset  = cpu.r[DX].x;
            dta_set     = 1;
            return 0;
        case 0x25:
            write16(0, AL * 4, cpu.r[DX].x);
            write16(0, AL * 4 + 2, cpu.s[DS]);
            return 0;
        case 0x26:                                          // copy the PSP
            memmove(address(cpu.r[DX].x, 0), address(psp, 0), 256);
            return 0;
        case 0x29: parse_name();                            return 0;
        case 0x2A: get_date();                              return 0;
        case 0x2B: set_date();                              return 0;
        case 0x2C: get_time();                              return 0;
        case 0x2D: set_time();                              return 0;
        case 0x2E: verify = AL;                             return 0;
        case 0x2F:
            cpu_segment(ES, dta_set ? dta_segment : psp);
            cpu.r[BX].x = dta_set ? dta_offset : PSP_TAIL;
            return 0;
        case 0x30:
            cpu.r[BX].x = AL == 1 ? 0 : 0xFF00;               // Microsoft
            cpu.r[CX].x = 0;
            AL = version_major;
            AH = version_minor;
            return 0;
        case 0x31:
            warn(_("Programs cannot stay in memory"));
            finish(AL);
        case 0x33:
            if (AL == 0) DL = break_check;
            if (AL == 1) break_check = DL & 1;
            if (AL == 5) DL = 1;                            // started from A:
            if (AL == 6) {
                BL = version_major;
                BH = version_minor;
                cpu.r[DX].x = 0;
            }
            return 0;
        case 0x34:
            cpu_segment(ES, DOS_SEGMENT);
            cpu.r[BX].x = IN_DOS;
            return 0;
        case 0x35:
            cpu.r[BX].x = read16(0, AL * 4);
            cpu_segment(ES, vector_segment(AL));
            return 0;
        case 0x36: free_space();                            return 0;
        case 0x37:
            if (AL == 0) DL = '/';                          // for options
            AL = 0;
            return 0;
        case 0x38: return country();
        case 0x39:
            path_at(path, DS, DX);
            new_name(path);
            r = bdos_call(0x39, (uint64_t)path);
            return r == ERR_EXISTS ? fail(DOS_ACCESS) : done(r);
        case 0x3A:
            return done(bdos_call(0x3A, (uint64_t)path_at(path, DS, DX)));
        case 0x3B:
            r = bdos_call(0x3B, (uint64_t)path_at(path, DS, DX));
            return r < 0 ? fail(DOS_PATH) : done(r);
        case 0x3C:
            return result(handle_create(path_at(path, DS, DX), cpu.r[CX].x, 0));
        case 0x3D:
            return result(handle_open(path_at(path, DS, DX), AL & 3));
        case 0x3E: return done(handle_close(cpu.r[BX].x));
        case 0x3F:
            return result(handle_read(cpu.r[BX].x, pointer(DS, DX), cpu.r[CX].x));
        case 0x40:
            return result(handle_write(cpu.r[BX].x, pointer(DS, DX), cpu.r[CX].x));
        case 0x41:
            return done(bdos_call(0x41, (uint64_t)path_at(path, DS, DX)));
        case 0x42: return seek();
        case 0x43: return attributes();
        case 0x44: return device_control();
        case 0x45: return result(handle_duplicate(cpu.r[BX].x));
        case 0x46: return done(handle_replace(cpu.r[BX].x, cpu.r[CX].x));
        case 0x47: return current_directory();
        case 0x48: return get_memory();
        case 0x49: return dos_result(memory_release(cpu.s[ES]));
        case 0x4A: return change_memory();
        case 0x4B: return execute();
        case 0x4C: return end_program(AL);
        case 0x4D:
            cpu.r[AX].x = exit_code;
            exit_code = 0;
            set_carry(0);
            return 0;
        case 0x4E:
            return dos_result(find_first(path_at(path, DS, DX), cpu.r[CX].x,
                                         dta()));
        case 0x4F: return dos_result(find_next(dta()));
        case 0x50: psp = cpu.r[BX].x;                         return 0;
        case 0x51:
        case 0x62: cpu.r[BX].x = psp;                         return 0;
        case 0x52:                                          // internal tables
            cpu_segment(ES, DOS_SEGMENT);
            cpu.r[BX].x = DOS_TABLES;
            return 0;
        case 0x54: AL = verify;                             return 0;
        case 0x55:                                          // PSP of a child
            memmove(address(cpu.r[DX].x, 0), address(psp, 0), 256);
            write16(cpu.r[DX].x, PSP_PARENT, psp);
            write16(cpu.r[DX].x, PSP_TOP, cpu.r[SI].x);
            write16(cpu.r[DX].x, PSP_TABLE, PSP_HANDLES);
            write16(cpu.r[DX].x, PSP_TABLE + 2, cpu.r[DX].x);
            psp = cpu.r[DX].x;
            return 0;
        case 0x56: return rename();
        case 0x57: return file_time();
        case 0x58:                                          // memory strategy
            if (AL == 0) return result(0);
            if (AL == 2) {                                  // above 640 KB?
                AL = 0;
                return done(0);
            }
            return AL == 1 ? done(0) : fail(DOS_FUNCTION);
        case 0x59:
            cpu.r[AX].x = last_error;
            BH = 13;                                        // other kind
            BL = 4;                                         // give up
            CH = 1;                                         // unknown place
            return 0;
        case 0x5A: return temporary_file();
        case 0x5B:
            return result(handle_create(path_at(path, DS, DX), cpu.r[CX].x, 1));
        case 0x5C: return done(0);                          // nobody else here
        case 0x60:
            if (short_path(name, path_at(path, DS, SI)) != 0)
                return fail(DOS_PATH);
            strcpy((char *)pointer(ES, DI), name);
            return done(0);
        case 0x63:                                          // DBCS
            if (AL == 0) {
                cpu_segment(DS, DOS_SEGMENT);
                cpu.r[SI].x = NO_DBCS;
            }
            if (AL == 2) DL = 0;
            AL = 0;
            set_carry(0);
            return 0;
        case 0x65: return extended_country();
        case 0x66:
            if (AL == 1) cpu.r[BX].x = cpu.r[DX].x = CODE_PAGE;
            return done(0);
        case 0x67:                                          // more handles
            return cpu.r[BX].x <= 20 ? done(0) : fail(DOS_TOO_MANY);
        case 0x68: return handle_info(cpu.r[BX].x) < 0 ? fail(DOS_HANDLE)
                                                     : done(0);
        case 0x6C: return extended_open();
    }
    return unsupported(nr);
}
