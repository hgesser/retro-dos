// Retro-DOS
// dos.c: int 21h, the functions of MS-DOS
//
// Many have the same number in our BDOS. The rest of the work is translating:
// segment and offset become an address, texts end with 0 instead of '$', and
// errors are reported with the carry flag and a positive number in AX

#include <libintl.h>
#include <nls.h>
#include <process.h>
#include <string.h>
#include "util.h"
#include "x86.h"

#define VERSION_MAJOR 5             // we claim to be MS-DOS 5.0
#define VERSION_MINOR 0
#define CODE_PAGE     437

// Data for programs, in the BIOS segment behind the routines
#define IN_DOS      0x600           // 1 byte, always 0
#define DOS_TABLES  0x620           // only the memory blocks are entered
#define CASE_MAP    0x500           // routine for upper case, does nothing

static uint16_t dta_segment, dta_offset;    // results of a search
static int      dta_set = 0;
static int      last_error = 0;
static unsigned exit_code = 0;              // of the last program
static int      break_check = 1, verify = 0;

static int scan_waiting = -1;       // second half of a special key

// ---- Helper functions ----

static uint8_t *pointer(int segment, int offset)
{
    return address(cpu.s[segment], cpu.r[offset]);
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
    cpu.r[AX] = error;
    set_carry(1);
    return 0;
}

// Result of a BDOS function: an error, or a value for AX
static int result(int64_t r)
{
    if (r == ERR_BREAK) return control_c();
    if (r < 0) return fail(dos_error(r));
    cpu.r[AX] = r;
    set_carry(0);
    return 0;
}

// The same if AX has no meaning
static int done(int64_t r)
{
    unsigned ax = cpu.r[AX];
    int end = result(r);
    if (r >= 0) cpu.r[AX] = ax;
    return end;
}

static int dos_result(int error)            // already a number of MS-DOS
{
    if (error) return fail(error);
    set_carry(0);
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
    if (r == ERR_BREAK) return control_c();
    if (n > room - 1) n = room - 1;
    buf[1] = n;
    memcpy(&buf[2], &line[2], n);
    buf[2 + n] = '\r';
    // The BDOS goes to the next line, but DOS stays in this one
    if (handle_is_console(1)) handle_write(1, "\x1b[A", 3);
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

static void get_date(void)
{
    struct date_time t;
    bdos_call(0x2A, (uint64_t)&t);
    cpu.r[CX] = t.year;
    DH = t.month;
    DL = t.day;
    AL = t.weekday;
}

static void set_date(void)
{
    struct date_time t = { .year = cpu.r[CX], .month = DH, .day = DL };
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

static int country(void)                            // function 38h
{
    if (cpu.r[DX] == 0xFFFF) return done(0);        // setting it: LANG does that
    uint8_t *p = pointer(DS, DX);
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
    cpu.r[BX] = german ? 49 : 1;
    return result(cpu.r[BX]);
}

static int capitalize(void)                         // part of function 65h
{
    uint8_t *p = pointer(DS, DX);
    unsigned n = 0;
    if (AL == 0x20) {
        char s[12] = { DL, 0 };
        split_name(s, (char[]){ DL, 0 });
        if (DL > ' ' && s[0] != ' ') DL = s[0];
        return done(0);
    }
    if (AL == 0x21)      n = cpu.r[CX];
    else if (AL == 0x22) n = strlen((char *)p);
    else                 return fail(DOS_FUNCTION);
    for (; n > 0; n--, p++)
        if (*p >= 'a' && *p <= 'z') *p -= 'a' - 'A';
    return done(0);
}

// ---- Drives and paths ----

// Function 36h. Old programs calculate with 16 bits, so we never report more
// than 2 GB
static void free_space(void)
{
    struct drive_info d;
    if ((int64_t)bdos_call2(0x36, DL, (uint64_t)&d) != 0) {
        cpu.r[AX] = 0xFFFF;
        return;
    }
    unsigned sectors = 1;
    while (sectors < 64 && d.total / 512 / sectors > 65000) sectors *= 2;
    uint64_t total = d.total / 512 / sectors, free = d.free / 512 / sectors;
    cpu.r[AX] = sectors;
    cpu.r[BX] = free  > 65000 ? 65000 : free;
    cpu.r[CX] = 512;
    cpu.r[DX] = total > 65000 ? 65000 : total;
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
        int64_t r = handle_create(path, cpu.r[CX], 1);
        if (r != ERR_EXISTS) return result(r);
    }
    return fail(DOS_ACCESS);
}

static int extended_open(void)                      // function 6Ch
{
    char path[PATH_SIZE];
    path_at(path, DS, SI);
    int exists = (int64_t)bdos_call(0x43, (uint64_t)path) >= 0;
    int action = exists ? DL & 15 : DL >> 4;
    int64_t r;
    if (action == 0) return fail(exists ? DOS_EXISTS : DOS_NOT_FOUND);
    if (exists && action == 1) {
        r = handle_open(path, BL & 3);
    } else {
        r = handle_create(path, cpu.r[CX], 0);
        action = exists ? 3 : 2;
    }
    if (r >= 0) cpu.r[CX] = action;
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
        if (attr >= 0) cpu.r[CX] = attr;
        return result(attr);
    }
    if (AL != 1) return fail(DOS_FUNCTION);
    return done(bdos_call2(0x7143, (uint64_t)path, cpu.r[CX]));
}

// ---- Handles ----

static int seek(void)                               // function 42h
{
    uint32_t offset = (uint32_t)cpu.r[CX] << 16 | cpu.r[DX];
    if (AL > 2) return fail(DOS_FUNCTION);
    int64_t r = handle_seek(cpu.r[BX], AL == 0 ? (int64_t)offset
                                               : (int32_t)offset, AL);
    if (r >= 0) cpu.r[DX] = r >> 16;
    return result(r < 0 ? r : r & 0xFFFF);
}

static int device_control(void)                     // function 44h
{
    unsigned function = AL;
    int info = handle_info(cpu.r[BX]);
    struct drive_info d;
    switch (function) {
        case 0x00:
        case 0x01:
        case 0x06:
        case 0x07:
            if (info < 0) return fail(DOS_HANDLE);
            if (function == 0) {
                cpu.r[DX] = info;
                return result(info);
            }
            if (function == 6)                      // can we read?
                AL = !handle_is_console(cpu.r[BX]) || input_ready() ? 0xFF : 0;
            if (function == 7) AL = 0xFF;
            return done(0);
        case 0x08:                                  // removable? 1 = no
        case 0x09:                                  // network?
        case 0x0E:                                  // several letters?
            if (bdos_call2(0x36, BL, (uint64_t)&d) != 0) return fail(DOS_DRIVE);
            if (function == 8) return result(1);
            if (function == 9) cpu.r[DX] = 0;
            else               AL = 0;
            return done(0);
        case 0x0A:
            cpu.r[DX] = 0;
            return done(0);
    }
    return fail(DOS_FUNCTION);
}

static int file_time(void)                          // function 57h
{
    uint16_t date, time;
    if (AL == 1)
        return done(handle_set_time(cpu.r[BX], cpu.r[DX], cpu.r[CX]));
    if (AL != 0) return fail(DOS_FUNCTION);
    int64_t r = handle_time(cpu.r[BX], &date, &time);
    if (r == 0) {
        cpu.r[DX] = date;
        cpu.r[CX] = time;
    }
    return done(r);
}

// ---- Programs and memory ----

static int execute(void)                            // function 4Bh
{
    char path[PATH_SIZE], tail[128];
    path_at(path, DS, DX);
    const unsigned segment = cpu.s[ES], block = cpu.r[BX];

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
    std_begin();
    int64_t r = run_program(path, tail, (const char *)address(env, 0));
    std_end();
    if (r == 0) exit_code = bdos_call(0x4D, 0) & 0xFF;
    return done(r);
}

static int get_memory(void)                         // function 48h
{
    unsigned largest, segment = memory_get(cpu.r[BX], psp, &largest);
    if (segment) return result(segment);
    cpu.r[BX] = largest;
    return fail(DOS_MEMORY);
}

static int change_memory(void)                      // function 4Ah
{
    unsigned largest;
    int error = memory_resize(cpu.s[ES], cpu.r[BX], &largest);
    if (error == DOS_MEMORY) cpu.r[BX] = largest;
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
    cpu.r[SI] += s - start;
}

// ---- Which function? ----

static int unsupported(unsigned nr)
{
    static int told = 0;
    // Functions 0Fh to 28h work with file control blocks as in CP/M
    if ((nr >= 0x0F && nr <= 0x17) || (nr >= 0x21 && nr <= 0x28)) {
        if (!told) warn(_("The program uses file functions of DOS 1, they are missing"));
        told = 1;
        AL = 0xFF;
        return 0;
    }
    if (nr < 0x2F) {
        AL = 0;
        return 0;
    }
    return fail(DOS_FUNCTION);
}

int dos_call(void)
{
    char path[PATH_SIZE], name[PATH_SIZE], c;
    unsigned nr = AH;
    int64_t r;

    switch (nr) {
        case 0x00: finish(0);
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
        case 0x19: AL = bdos_call(0x19, 0);                 return 0;
        case 0x1A:
            dta_segment = cpu.s[DS];
            dta_offset  = cpu.r[DX];
            dta_set     = 1;
            return 0;
        case 0x25:
            write16(0, AL * 4, cpu.r[DX]);
            write16(0, AL * 4 + 2, cpu.s[DS]);
            return 0;
        case 0x26:                                          // copy the PSP
            memmove(address(cpu.r[DX], 0), address(psp, 0), 256);
            return 0;
        case 0x29: parse_name();                            return 0;
        case 0x2A: get_date();                              return 0;
        case 0x2B: set_date();                              return 0;
        case 0x2C: get_time();                              return 0;
        case 0x2D: set_time();                              return 0;
        case 0x2E: verify = AL;                             return 0;
        case 0x2F:
            cpu.s[ES] = dta_set ? dta_segment : psp;
            cpu.r[BX] = dta_set ? dta_offset : PSP_TAIL;
            return 0;
        case 0x30:
            AL = VERSION_MAJOR;
            AH = VERSION_MINOR;
            cpu.r[BX] = cpu.r[CX] = 0;
            return 0;
        case 0x31:
            warn(_("Programs cannot stay in memory"));
            finish(AL);
        case 0x33:
            if (AL == 0) DL = break_check;
            if (AL == 1) break_check = DL & 1;
            if (AL == 5) DL = 1;                            // started from A:
            if (AL == 6) {
                BL = VERSION_MAJOR;
                BH = VERSION_MINOR;
                cpu.r[DX] = 0;
            }
            return 0;
        case 0x34:
            cpu.s[ES] = BIOS_SEGMENT;
            cpu.r[BX] = IN_DOS;
            return 0;
        case 0x35:
            cpu.r[BX] = read16(0, AL * 4);
            cpu.s[ES] = vector_segment(AL);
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
            return result(handle_create(path_at(path, DS, DX), cpu.r[CX], 0));
        case 0x3D:
            return result(handle_open(path_at(path, DS, DX), AL & 3));
        case 0x3E: return done(handle_close(cpu.r[BX]));
        case 0x3F:
            return result(handle_read(cpu.r[BX], pointer(DS, DX), cpu.r[CX]));
        case 0x40:
            return result(handle_write(cpu.r[BX], pointer(DS, DX), cpu.r[CX]));
        case 0x41:
            return done(bdos_call(0x41, (uint64_t)path_at(path, DS, DX)));
        case 0x42: return seek();
        case 0x43: return attributes();
        case 0x44: return device_control();
        case 0x45: return result(handle_duplicate(cpu.r[BX]));
        case 0x46: return done(handle_replace(cpu.r[BX], cpu.r[CX]));
        case 0x47: return current_directory();
        case 0x48: return get_memory();
        case 0x49: return dos_result(memory_release(cpu.s[ES]));
        case 0x4A: return change_memory();
        case 0x4B: return execute();
        case 0x4C: finish(AL);
        case 0x4D:
            cpu.r[AX] = exit_code;
            exit_code = 0;
            set_carry(0);
            return 0;
        case 0x4E:
            return dos_result(find_first(path_at(path, DS, DX), cpu.r[CX],
                                         dta()));
        case 0x4F: return dos_result(find_next(dta()));
        case 0x50: psp = cpu.r[BX];                         return 0;
        case 0x51:
        case 0x62: cpu.r[BX] = psp;                         return 0;
        case 0x52:                                          // internal tables
            write16(BIOS_SEGMENT, DOS_TABLES - 2, memory_first);
            cpu.s[ES] = BIOS_SEGMENT;
            cpu.r[BX] = DOS_TABLES;
            return 0;
        case 0x54: AL = verify;                             return 0;
        case 0x56: return rename();
        case 0x57: return file_time();
        case 0x58:                                          // memory strategy
            if (AL == 0) return result(0);
            return AL == 1 ? done(0) : fail(DOS_FUNCTION);
        case 0x59:
            cpu.r[AX] = last_error;
            BH = 13;                                        // other kind
            BL = 4;                                         // give up
            CH = 1;                                         // unknown place
            return 0;
        case 0x5A: return temporary_file();
        case 0x5B:
            return result(handle_create(path_at(path, DS, DX), cpu.r[CX], 1));
        case 0x5C: return done(0);                          // nobody else here
        case 0x60:
            if (short_path(name, path_at(path, DS, SI)) != 0)
                return fail(DOS_PATH);
            strcpy((char *)pointer(ES, DI), name);
            return done(0);
        case 0x65: return capitalize();
        case 0x66:
            if (AL == 1) cpu.r[BX] = cpu.r[DX] = CODE_PAGE;
            return done(0);
        case 0x67:                                          // more handles
            return cpu.r[BX] <= 20 ? done(0) : fail(DOS_TOO_MANY);
        case 0x68: return handle_info(cpu.r[BX]) < 0 ? fail(DOS_HANDLE)
                                                     : done(0);
        case 0x6C: return extended_open();
    }
    return unsupported(nr);
}
