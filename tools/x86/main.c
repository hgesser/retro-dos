// Retro-DOS
// main.c: runs programs for MS-DOS
//
// x86 program [parameters]
//
// COMMAND.COM calls this itself for .com and .exe files that are not made for
// Retro-DOS. The instructions of the program are executed one after the other
// (cpu.c). When it calls DOS, we pass that on to our own BDOS (dos.c)

#include <libintl.h>
#include <string.h>
#include "util.h"
#include "x86.h"

#define NAME_SIZE (PATH_SIZE + 8)

uint16_t psp;

void copy_text(char *dst, const char *src, int size)
{
    int n = 0;
    while (n < size - 1 && src[n]) {
        dst[n] = src[n];
        n++;
    }
    dst[n] = 0;
}

void warn(const char *text)
{
    out_err("x86: ");
    message(text);
}

// Text that programs write directly to the memory of the graphics card does not
// appear. Tell that once, otherwise one would wonder
void check_screen(void)
{
    static int told = 0;
    for (unsigned i = 0; !told && i < 80 * 25; i++) {
        unsigned c = read8(0xB800, 2 * i);
        if (c != 0 && c != ' ') {
            told = 1;
            warn(_("The program writes directly to the screen memory. This is not visible yet"));
        }
    }
}

void finish(int code)
{
    check_screen();
    bdos_call(0x4C, code & 0xFF);
    for (;;)
        ;
}

// ---- Loading ----

// The start of an .exe file
struct exe_header {
    uint16_t magic;                 // "MZ"
    uint16_t last_page;             // bytes in the last page, 0 = 512
    uint16_t pages;                 // of 512 bytes each, with this header
    uint16_t relocations;
    uint16_t header_size;           // from here on in paragraphs
    uint16_t min_memory, max_memory;    // in addition to the program
    uint16_t ss, sp;
    uint16_t checksum;
    uint16_t ip, cs;
    uint16_t relocation_offset;
};

struct image {
    int64_t  handle;
    int      is_exe;
    struct   exe_header header;
    uint32_t start, size;           // position in the file, bytes
};

static int64_t read_at(int64_t handle, uint32_t pos, void *buf, uint32_t n)
{
    int64_t r = bdos_call3(0x42, handle, pos, SEEK_FROM_START);
    return r < 0 ? r : (int64_t)bdos_call3(0x3F, handle, (uint64_t)buf, n);
}

static int open_image(const char *path, struct image *m)
{
    m->handle = bdos_call2(0x3D, (uint64_t)path, OPEN_READ);
    if (m->handle < 0) return dos_error(m->handle);

    int64_t length = bdos_call3(0x42, m->handle, 0, SEEK_FROM_END);
    memset(&m->header, 0, sizeof m->header);
    int64_t n = read_at(m->handle, 0, &m->header, sizeof m->header);
    const struct exe_header *h = &m->header;
    m->is_exe = n == sizeof *h
                && (h->magic == 0x5A4D || h->magic == 0x4D5A);
    m->start = 0;
    m->size  = length > 0 ? length : 0;
    if (m->is_exe) {
        uint32_t end = h->pages * 512u;
        if (end && h->last_page & 511) end -= 512 - (h->last_page & 511);
        if (end < m->size) m->size = end;
        m->start = h->header_size * 16u;
        m->size  = m->size > m->start ? m->size - m->start : 0;
    }
    if (m->size == 0) {
        bdos_call(0x3E, m->handle);
        return DOS_FORMAT;
    }
    return 0;
}

// Read the program to a segment and adjust the places in an .exe file that
// contain segments. Closes the file
static int load_image(struct image *m, unsigned segment, unsigned relocation)
{
    int error = 0;
    uint32_t base = segment << 4;
    if (base + m->size > MEMORY_TOP << 4) {
        error = DOS_MEMORY;
    } else if (read_at(m->handle, m->start, &mem[base], m->size)
               != (int64_t)m->size) {
        error = DOS_FORMAT;
    }
    for (unsigned i = 0; m->is_exe && !error && i < m->header.relocations; i++) {
        uint16_t place[2];              // offset, segment
        if (read_at(m->handle, m->header.relocation_offset + 4 * i, place, 4)
            != 4) {
            error = DOS_FORMAT;
            break;
        }
        unsigned s = segment + place[1];
        write16(s, place[0], read16(s, place[0]) + relocation);
    }
    bdos_call(0x3E, m->handle);
    return error;
}

int load_overlay(const char *path, unsigned segment, unsigned relocation)
{
    struct image m;
    int error = open_image(path, &m);
    return error ? error : load_image(&m, segment, relocation);
}

// ---- Environment and PSP ----

// COMMAND.COM of MS-DOS sometimes loads parts of itself again, from the path in
// COMSPEC. Our own COMMAND.COM is of no use to it
static const char *with_comspec(const char *env, const char *path)
{
    static char copy[ENV_SIZE + PATH_SIZE];
    const char *last = strrchr(path, '\\');
    char *dst = copy;
    if (!equal(last ? last + 1 : path, "command.com")) return env;
    strcpy(dst, "COMSPEC=");
    strcat(dst, path);
    dst += strlen(dst) + 1;
    for (; *env && dst + strlen(env) < copy + sizeof copy - 2;
         env += strlen(env) + 1) {
        if (strnicmp(env, "COMSPEC=", 8) == 0) continue;
        strcpy(dst, env);
        dst += strlen(dst) + 1;
    }
    *dst = 0;
    return copy;
}

// Block with the variables and the path of the program, 0 = no room
static unsigned make_environment(const char *env, const char *path)
{
    char name[PATH_SIZE];
    unsigned n = 0, largest;
    if (short_path(name, path) != 0) copy_text(name, path, sizeof name);
    env = with_comspec(env, name);
    while (env[n] || (n > 0 && env[n - 1])) n++;

    unsigned size = n + 1 + 1 + 2 + strlen(name) + 1;
    unsigned segment = memory_get((size + 15) / 16, 8, &largest);
    if (!segment) return 0;
    uint8_t *p = address(segment, 0);
    memcpy(p, env, n);
    p += n;
    if (n == 0) *p++ = 0;               // ends with two zeros in any case
    *p++ = 0;
    *p++ = 1;
    *p++ = 0;
    memcpy(p, name, strlen(name) + 1);
    return segment;
}

static void make_psp(unsigned env, unsigned top, const char *tail)
{
    static const uint8_t cpm[] = {          // int 20h
        0xCD, 0x20,
    };
    static const uint8_t call_dos[] = {     // int 21h, RETF
        0xCD, 0x21, 0xCB,
    };
    memset(address(psp, 0), 0, 256);
    memcpy(address(psp, 0), cpm, sizeof cpm);
    write16(psp, PSP_TOP, top);
    write8(psp, 5, 0x9A);                   // CALL far, for programs that
    write16(psp, 6, STUB(CALL_CPM));        // come from CP/M
    write16(psp, 8, BIOS_SEGMENT);
    for (int i = 0; i < 3; i++) {           // int 22h to 24h
        write16(psp, PSP_END + 4 * i, read16(0, (0x22 + i) * 4));
        write16(psp, PSP_END + 2 + 4 * i, read16(0, (0x22 + i) * 4 + 2));
    }
    // Another segment than our own, which is what only the first COMMAND.COM has.
    // It would never end
    write16(psp, PSP_PARENT, memory_first);
    write16(psp, PSP_ENV, env);
    write16(psp, PSP_COUNT, 20);
    write16(psp, PSP_TABLE, PSP_HANDLES);
    write16(psp, PSP_TABLE + 2, psp);
    memcpy(address(psp, 0x50), call_dos, sizeof call_dos);

    // The parameters begin with a space, as COMMAND.COM does it in MS-DOS
    char *p = (char *)address(psp, PSP_TAIL);
    int n = 0;
    if (*tail) p[1 + n++] = ' ';
    while (*tail && n < 126) p[1 + n++] = *tail++;
    p[0] = n;
    p[1 + n] = '\r';
}

// The first two parameters are in the PSP as names for the old file functions.
// Returns whether the drive exists, for AL and AH at the start
static int first_drive(const char *tail, int nr)
{
    uint8_t *fcb = address(psp, nr == 0 ? PSP_FCB1 : PSP_FCB2);
    struct drive_info info;
    while (*tail == ' ') tail++;
    for (; nr > 0; nr--) {
        while (*tail && *tail != ' ') tail++;
        while (*tail == ' ') tail++;
    }
    int drive = 0;
    if (tail[0] && tail[1] == ':') {
        drive = lower(tail[0]) - 'a' + 1;
        tail += 2;
    }
    fcb[0] = drive;
    split_name((char *)&fcb[1], tail);
    return drive == 0 || (int64_t)bdos_call2(0x36, drive, (uint64_t)&info) == 0;
}

// ---- Start ----

static int start(const char *path, const char *tail, const char *env)
{
    struct image m;
    unsigned largest, needed, wanted;
    int error = open_image(path, &m);
    if (error) return error;

    unsigned paragraphs = (m.size + 15) / 16;
    if (m.is_exe) {
        needed = 16 + paragraphs + m.header.min_memory;
        wanted = 16 + paragraphs + (m.header.max_memory ? m.header.max_memory
                                                        : 0xFFFF);
    } else {
        if (m.size > 0xFE00) error = DOS_FORMAT;    // 64 KB, PSP and stack
        needed = 0x1000;
        wanted = 0xFFFF;
    }
    unsigned env_segment = error ? 0 : make_environment(env, path);
    if (!env_segment) {
        bdos_call(0x3E, m.handle);
        return error ? error : DOS_MEMORY;
    }
    memory_get(0xFFFF, 8, &largest);
    if (largest < needed) {
        bdos_call(0x3E, m.handle);
        return DOS_MEMORY;
    }
    if (wanted > largest) wanted = largest;
    psp = memory_get(wanted, 8, &largest);
    memory_owner(psp, psp);
    memory_owner(env_segment, psp);
    copy_text((char *)address(psp - 1, 8), "PROGRAM", 8);

    make_psp(env_segment, psp + wanted, tail);
    files_init();
    error = load_image(&m, psp + 16, psp + 16);
    if (error) return error;

    AL = first_drive(tail, 0) ? 0 : 0xFF;
    AH = first_drive(tail, 1) ? 0 : 0xFF;
    cpu.r[CX] = 0x00FF;
    cpu.r[DX] = psp;
    cpu.s[DS] = cpu.s[ES] = psp;
    if (m.is_exe) {
        cpu.s[CS] = psp + 16 + m.header.cs;
        cpu.ip    = m.header.ip;
        cpu.s[SS] = psp + 16 + m.header.ss;
        cpu.r[SP] = m.header.sp;
    } else {
        cpu.s[CS] = cpu.s[SS] = psp;
        cpu.ip    = 0x100;
        cpu.r[SP] = 0xFFFE;             // there is a 0, so that RET gets to
        write16(psp, 0xFFFE, 0);        // int 20h
    }
    cpu.r[SI] = cpu.ip;
    cpu.r[DI] = cpu.r[SP];
    cpu.interrupt = 1;
    cpu.zero = 1;
    return 0;
}

// For "x86 test": look for test, test.com and test.exe
static int find_program(char *path, const char *name)
{
    static const char endings[3][5] = { "", ".com", ".exe" };
    char full[NAME_SIZE];
    for (int i = 0; i < 3; i++) {
        copy_text(full, name, sizeof full - 5);
        strcat(full, endings[i]);
        int64_t attr = bdos_call(0x43, (uint64_t)full);
        if (attr >= 0 && !(attr & FILE_DIR))
            return bdos_call2(0x60, (uint64_t)full, (uint64_t)path) == 0;
    }
    return 0;
}

uint64_t dos_main(const char *args, const char *env)
{
    char name[NAME_SIZE], path[PATH_SIZE];

    const char *tail = word(name, sizeof name, args ? args : "");
    if (name[0] == 0 || equal(name, "/?")) {
        message(_("Usage: x86 program [parameters]"));
        message(_("Runs .com and .exe files for MS-DOS"));
        return 1;
    }
    if (!find_program(path, name)) {
        out_err("x86: ");
        out_err(name);
        out_err(": ");
        message(_("File not found"));
        return 1;
    }

    bios_init();
    memory_init();
    dos_init();
    int error = start(path, tail, env);
    if (error) {
        out_err("x86: ");
        out_err(name);
        out_err(": ");
        message(error == DOS_MEMORY ? _("Not enough memory")
                : error == DOS_FORMAT ? _("Not a program, or damaged")
                                      : _("File not found"));
        return 1;
    }
    for (;;) {
        cpu_run(20000);
        bios_poll();
    }
}
