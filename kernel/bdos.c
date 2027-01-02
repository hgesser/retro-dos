// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bdos.c

#include "bios.h"
#include "bdos.h"
#include "path.h"
#include "file.h"
#include "clock.h"
#include "console.h"
#include "core.h"
#include "drives.h"
#include "fork.h"
#include "log.h"
#include "memory.h"
#include "mmu.h"
#include "net.h"
#include "program.h"
#include "reboot.h"
#include "service.h"
#include "share.h"
#include "system.h"
#include "rng.h"
#include "timer.h"
#include "usbkbd.h"
#include "wlan.h"

// Function 11Dh
static int large_screen(struct screen_size *size)
{
    uint32_t w = size->width, h = size->height;
    if (w == 0 || w > 1920) w = 1920;
    if (h == 0 || h > 1200) h = 1200;
    if (w < 640) w = 640;
    if (h < 480) h = 480;
    bios.graphics(LARGE_MODE(w, h));
    bios.screen_size(size);
    return size->width ? 0 : ERR_NOT_FOUND;
}

static void copy_str(char *dst, const char *src)
{
    while ((*dst++ = *src++))
        ;
}

// Functions 36h and 47h count like this: 0 = current drive, 1 = A:, ...
static int drive_number(uint64_t drive)
{
    return drive == 0 ? get_current_drive() : (int)drive - 1;
}

static uint64_t drive_info(uint64_t drive, struct drive_info *d)
{
    struct volume *v = get_drive(drive_number(drive));
    if (!v) return (uint64_t)-2;

    uint64_t bytes = v->cluster_size * 512;     // per cluster
    fat_label(v, d->label);
    d->total = v->cluster_count * bytes;
    d->free  = fat_free(v) * bytes;
    return 0;
}

static uint64_t find_next(struct find_data *d)
{
    struct dir_pos p = { d->cluster, d->index };
    struct fat_entry f;

    // The medium may have been removed since the last call
    const struct volume *v = find_volume(d->mount);
    if (!v) return (uint64_t)-1;
    while (fat_next(v, &p, &f)) {
        // dir does not show the short name, so it only counts when it is given
        // exactly. Otherwise "del *1.txt" would also match "NAME~1.TXT"
        if (!match_name(d->pattern, f.name)
            && !same_name(d->pattern, f.short_name))
            continue;
        d->cluster = p.cluster;
        d->index   = p.index;
        copy_str(d->name, f.name);
        copy_str(d->short_name, f.short_name);
        d->attr = f.attr;
        d->date = f.date;
        d->time = f.time;
        d->size = f.size;
        return 0;
    }
    d->cluster = 0;                 // further calls find nothing either
    return (uint64_t)-1;
}

static uint64_t find_first(const char *pattern, struct find_data *d)
{
    struct location l;
    const char *last;                   // pattern after the path

    d->cluster = 0;
    int r = path_walk(pattern, &l, &last);
    if (r != 0) return (uint64_t)r;

    unsigned n = 0;
    while (last[n]) n++;
    if (n >= sizeof d->pattern) return (uint64_t)-1;
    copy_str(d->pattern, last);
    d->mount = l.volume->mount;

    struct dir_pos p;
    fat_first(l.dir, &p);
    d->cluster = p.cluster;
    d->index   = p.index;
    return find_next(d);
}

// Attributes of a file or directory
static uint64_t get_attr(const char *path)
{
    struct location l;
    struct fat_entry f;
    int r = path_find(path, &l, &f);
    return r == 0 ? f.attr : (uint64_t)r;
}

// always to the console, even if output is redirected
static void print_str(const char *s)
{
    while (*s)
        bios.conout(*s++);
}

// output of the program, goes to handle 1
static void put_str(const char *s)
{
    uint64_t n = 0;
    while (s[n]) n++;
    file_write(HANDLE_OUT, s, n);
}

static void put_char(char c)
{
    file_write(HANDLE_OUT, &c, 1);
}

// Characters typed ahead. We also fetch them in between, because only then do
// we notice Ctrl-C while a program is computing and printing
static char     keys[64];
static unsigned key_first = 0, key_count = 0;
static int      break_seen = 0;

// Waiting for the next key is the right moment to look for new media: no
// command is halfway through. Not shortly after a key though, so that typing
// does not stutter
#define CHECK_INTERVAL 1000000          // microseconds
static uint64_t last_check = 0;

static void check_devices(void)
{
    print_later(1);
    bios.poll_devices();
    drives_update();
    print_later(0);
    last_check = micros();
}

static void idle(void)
{
    if (micros() - last_check >= CHECK_INTERVAL) check_devices();
}

// Shall the program end? Programs on another core have no keyboard, see core.c
static int break_wanted(void)
{
    return core_number() == 0 ? break_seen : core_stopped();
}

static void poll_keys(void)
{
    net_poll();
    if (core_number() != 0) return;
    while (key_count < sizeof keys && bios.conready()) {
        char c = bios.conin();
        last_check = micros();
        if (c == CTRL_C) {
            key_count = 0;              // also discard what was typed ahead
            break_seen = 1;
        } else {
            keys[(key_first + key_count++) % sizeof keys] = c;
        }
    }
}

// End the program if Ctrl-C was pressed. COMMAND.COM asks for this itself
// instead, see 33h
static void check_break(void)
{
    poll_keys();
    if (break_wanted() && !*exec_handles_break()) {
        if (core_number() == 0) print_str("^C\r\n");
        program_end(EXIT_BREAK);
    }
}

void keep_waiting(void)
{
    check_break();
    if (core_number() == 0) idle();
    kernel_yield();
}

int key_or_message(void)
{
    for (;;) {
        check_break();
        if (key_count > 0 || break_seen) return 1;
        if (print_waiting()) return 0;
        idle();
        kernel_yield();
    }
}

char read_key(void)
{
    check_break();
    while (key_count == 0 && !break_seen) {
        idle();
        kernel_yield();
        check_break();
    }
    if (break_seen) return CTRL_C;
    char c = keys[key_first];
    key_first = (key_first + 1) % sizeof keys;
    key_count--;
    return c;
}

// Next character of an ESC sequence. A sequence arrives in one piece, so after
// a short pause it was the Esc key: 0
char next_sequence_key(void)
{
    uint64_t start = micros();
    do {
        poll_keys();
        if (key_count > 0) return read_key();
        kernel_yield();
    } while (micros() - start < 50000 && !break_seen);
    return 0;
}

// Character from handle 0, Ctrl-Z at the end of a file
static char input_char(int echo)
{
    char c;
    if (file_is_console(HANDLE_IN)) {
        c = read_key();
        if (echo && c != CTRL_C) bios.conout(c);
    } else {
        check_break();
        if (file_read(HANDLE_IN, &c, 1) != 1) return CTRL_Z;
        if (echo) put_char(c);
    }
    return c;
}

// Line from handle 0. When read from a file, it also appears in the output as
// if it had been typed. What does not fit into the buffer is dropped
static int input_line(uint8_t *buf)
{
    // Earlier lines and Tab only in COMMAND.COM, which handles Ctrl-C itself,
    // and not for short fields such as the date
    if (file_is_console(HANDLE_IN))
        return read_line(buf, *exec_handles_break() && buf[0] >= 80);

    char c = 0;
    int n = 0, max = buf[0], any = 0;
    if (max == 0) return 0;
    while (c != '\n' && file_read(HANDLE_IN, &c, 1) == 1 && c != CTRL_Z) {
        any = 1;
        if ((uint8_t)c >= 0x20 && n < max - 1) buf[2 + n++] = c;
    }
    buf[1] = n;
    buf[2 + n] = 0;
    if (!any) return ERR_END;
    put_str((const char *)&buf[2]);
    put_str("\r\n");
    return 0;
}

// The screen and the mouse belong to the programs on core 0
static int needs_screen(uint64_t function)
{
    return function == 0x100 || function == 0x101 || function == 0x107
           || function == 0x109 || (function >= 0x11D && function <= 0x11F);
}

// New functions also belong in docs/bdos/functions.txt, then call "make docs"
void bdos(struct frame *f)
{
    if (core_number() != 0 && needs_screen(f->x[8])) {
        f->x[0] = (uint64_t)ERR_ACCESS;
        return;
    }
    switch (f->x[8]) {
        case 0x01:          // read a character, with echo
            f->x[0] = (uint8_t)input_char(1);
            break;
        case 0x02:          // print a character
            check_break();
            put_char((char)f->x[0]);
            break;
        case 0x08:          // read a character, no echo
            f->x[0] = (uint8_t)input_char(0);
            break;
        case 0x09:          // print text, ends with 0
            check_break();
            put_str((const char *)f->x[0]);
            break;
        case 0x0A:          // read a line, x0 = buffer
            check_break();
            f->x[0] = (uint64_t)input_line((uint8_t *)f->x[0]);
            break;
        case 0x0B:          // is a character waiting? 1 = yes
            check_break();
            f->x[0] = key_count > 0 || break_wanted()
                      || !file_is_console(HANDLE_IN);
            if (f->x[0] == 0) idle();
            break;
        case 0x33:          // Ctrl-C, see BREAK_...
            if (f->x[0] == BREAK_HANDLE) *exec_handles_break() = 1;
            if (f->x[0] == BREAK_DEFAULT) *exec_handles_break() = 0;
            if (f->x[0] == BREAK_CLEAR && core_number() == 0) break_seen = 0;
            if (f->x[0] == BREAK_SET && core_number() == 0) break_seen = 1;
            check_break();
            f->x[0] = break_wanted();
            break;
        case 0x0E:          // set current drive, 0 = A:
            f->x[0] = (uint64_t)set_current_drive((int)f->x[0]);
            break;
        case 0x19:          // get current drive
            f->x[0] = (uint64_t)get_current_drive();
            break;
        case 0x2A:          // get date and time, x0 = target.
        case 0x2C:          // Both numbers fill all fields
            clock_get((struct date_time *)f->x[0]);
            break;
        case 0x2B:          // set date
            f->x[0] = (uint64_t)clock_set_date((struct date_time *)f->x[0]);
            break;
        case 0x2D:          // set time
            f->x[0] = (uint64_t)clock_set_time((struct date_time *)f->x[0]);
            break;
        case 0x36:          // name, size and free space of a drive
            f->x[0] = drive_info(f->x[0], (struct drive_info *)f->x[1]);
            break;
        case 0x4E:          // find first matching file
            f->x[0] = find_first((const char *)f->x[0],
                                 (struct find_data *)f->x[1]);
            break;
        case 0x4F:          // next matching file
            f->x[0] = find_next((struct find_data *)f->x[0]);
            break;
        case 0x3B:          // set current directory
            f->x[0] = (uint64_t)path_change((const char *)f->x[0]);
            break;
        case 0x39:          // create directory: x0 = path
            f->x[0] = (uint64_t)dir_create((const char *)f->x[0]);
            break;
        case 0x3A:          // remove empty directory: x0 = path
            f->x[0] = (uint64_t)dir_delete((const char *)f->x[0]);
            break;
        case 0x3C:          // create or truncate file: x0 = path,
                            // x1 = attributes of a new file
            f->x[0] = (uint64_t)file_create((const char *)f->x[0],
                                            (int)f->x[1]);
            break;
        case 0x3D:          // open file: x0 = path, x1 = mode
            f->x[0] = (uint64_t)file_open((const char *)f->x[0],
                                          (int)f->x[1]);
            break;
        case 0x3E:          // close file: x0 = handle
            f->x[0] = (uint64_t)file_close((int)f->x[0]);
            break;
        case 0x68:          // commit file: as 3Eh, but it stays open
            f->x[0] = (uint64_t)file_commit((int)f->x[0]);
            break;
        case 0x3F:          // read: x0 = handle, x1 = buffer, x2 = count
            check_break();
            f->x[0] = (uint64_t)file_read((int)f->x[0], (void *)f->x[1],
                                          f->x[2]);
            break;
        case 0x40:          // write, parameters as for 3Fh
            check_break();
            f->x[0] = (uint64_t)file_write((int)f->x[0],
                                           (const void *)f->x[1], f->x[2]);
            break;
        case 0x41:          // delete file: x0 = path
            f->x[0] = (uint64_t)file_delete((const char *)f->x[0]);
            break;
        case 0x42:          // seek: x0 = handle, x1 = offset, x2 = from where
            f->x[0] = (uint64_t)file_seek((int)f->x[0], (int64_t)f->x[1],
                                          (int)f->x[2]);
            break;
        case 0x43:          // get attributes, negative = not found
            f->x[0] = get_attr((const char *)f->x[0]);
            break;
        case 0x7143:        // set attributes: x0 = path, x1 = attributes
            f->x[0] = (uint64_t)file_set_attr((const char *)f->x[0],
                                              (int)f->x[1]);
            break;
        case 0x44:          // handle x0: 1 = console, 0 = file or NUL
            f->x[0] = (uint64_t)file_is_console((int)f->x[0]);
            break;
        case 0x45:          // second handle for x0, the first free one from x1 on
            f->x[0] = (uint64_t)file_duplicate((int)f->x[0], (int)f->x[1]);
            break;
        case 0x46:          // redirect: x1 now refers to x0, see file.h.
                            // Returns the old assignment. x0 = -1: only that
            f->x[0] = (uint64_t)file_redirect((int)f->x[0], (int)f->x[1]);
            break;
        case 0x47:          // current directory of a drive,
                            // without the leading "A:\"
            f->x[0] = (uint64_t)path_current(drive_number(f->x[0]),
                                             (char *)f->x[1]);
            break;
        case 0x56:          // rename, move: x0 = old, x1 = new
            f->x[0] = (uint64_t)file_rename((const char *)f->x[0],
                                            (const char *)f->x[1]);
            break;
        case 0x57:          // set time: x0 = handle, x1 = date, x2 = time
            f->x[0] = (uint64_t)file_set_time((int)f->x[0],
                                              (uint16_t)f->x[1],
                                              (uint16_t)f->x[2]);
            break;
        case 0x60:          // build a full path
            f->x[0] = (uint64_t)path_full((const char *)f->x[0],
                                          (char *)f->x[1]);
            break;
        case 0x48:          // allocate memory: x0 = bytes. Returns the
                            // address, 0 = not that much is free
            f->x[0] = memory_allocate(f->x[0]);
            break;
        case 0x49:          // and give it back: x0 = address
            f->x[0] = (uint64_t)memory_free(f->x[0]);
            break;
        case 0x4B:          // start a program: x0 = name, x1 = parameters,
                            // x2 = environment or 0. Returns 0 or ERR_...
            f->x[0] = (uint64_t)exec((const char *)f->x[0],
                                     (const char *)f->x[1],
                                     (const char *)f->x[2]);
            break;
        case 0x4D:          // exit code of the last program
            f->x[0] = exec_code();
            break;
        case 0x4C:          // end the program, code in x0
            program_end(f->x[0]);
        // From 100h: screen, which in DOS is the job of the BIOS (int 10h)
        case 0x100:         // graphics on or off, returns the old value
            f->x[0] = (uint64_t)bios.graphics(f->x[0] != 0);
            break;
        case 0x101:         // draw an image: x0 = pointer, see image.h
            bios.draw((const struct image *)f->x[0]);
            break;
        case 0x102:         // get text from the screen: x0 = room for
                            // 80 x 30 cells of 16 bits, see console.h
            f->x[0] = (uint64_t)bios.read_text((uint16_t *)f->x[0]);
            break;
        // Devices and drives, see devices.h
        case 0x103:         // check now whether anything has changed
            if (core_number() == 0) check_devices();
            f->x[0] = 0;
            break;
        case 0x104:         // PCI device: x0 = number from 0, x1 = pointer.
                            // Negative = no more, same for 105h
            f->x[0] = (uint64_t)bios.pci_device(f->x[0],
                                                (struct pci_info *)f->x[1]);
            break;
        case 0x105:         // USB device, parameters as for 104h
            f->x[0] = (uint64_t)bios.usb_device(f->x[0],
                                                (struct usb_info *)f->x[1]);
            break;
        case 0x106:         // place of a drive: x0 as for 36h, x1 = pointer
            f->x[0] = drive_place(drive_number(f->x[0]),
                                  (struct drive_place *)f->x[1]) == 0
                      ? 0 : (uint64_t)ERR_DRIVE;
            break;
        // Images of the characters, see console.h
        case 0x107:         // change: x0 = first one, x1 = count, x2 = pointer,
                            // 0 = back to the usual ones
            bios.set_glyphs(f->x[0], f->x[1], (const uint8_t *)f->x[2]);
            f->x[0] = 0;
            break;
        case 0x108:         // get all 256: x0 = pointer
            bios.get_glyphs((uint8_t *)f->x[0]);
            f->x[0] = 0;
            break;
        case 0x109:         // print the symbol of character x0, also of \r etc.
            bios.symbol(f->x[0]);
            f->x[0] = 0;
            break;
        case 0x10A:         // network adapter, parameters as for 104h
        {
            struct net_info *info = (struct net_info *)f->x[1];
            uint32_t n = f->x[0];
            f->x[0] = (uint64_t)net_device(n, info);
        }
            break;
        case 0x10B:         // known addresses: x0 = number from 0, x1 = pointer
            f->x[0] = (uint64_t)net_arp_entry(f->x[0],
                                              (struct arp_entry *)f->x[1]);
            break;
        case 0x10C:         // who has this address? x0 = pointer
            f->x[0] = (uint64_t)net_arp((struct arp_entry *)f->x[0]);
            break;
        case 0x10D:         // ping: x0 = pointer
            f->x[0] = (uint64_t)net_ping((struct ping *)f->x[0]);
            break;
        case 0x10E:         // open UDP socket: x0 = port, 0 = any
            f->x[0] = (uint64_t)net_udp_open(f->x[0]);
            break;
        case 0x10F:         // send UDP packet: x0 = pointer
            f->x[0] = (uint64_t)net_udp_send((const struct udp_packet *)f->x[0]);
            break;
        case 0x110:         // receive UDP packet: x0 = pointer
            f->x[0] = (uint64_t)net_udp_receive((struct udp_packet *)f->x[0]);
            break;
        case 0x111:         // close UDP socket: x0 = number
            f->x[0] = (uint64_t)net_udp_close((int)f->x[0]);
            break;
        case 0x112:         // connect by TCP: x0 = pointer
            f->x[0] = (uint64_t)net_tcp_connect((const struct tcp_connect *)f->x[0]);
            break;
        case 0x113:         // send by TCP: x0 = pointer
            f->x[0] = (uint64_t)net_tcp_send((const struct tcp_data *)f->x[0]);
            break;
        case 0x114:         // receive by TCP: x0 = pointer
            f->x[0] = (uint64_t)net_tcp_receive((struct tcp_data *)f->x[0]);
            break;
        case 0x115:         // close TCP socket: x0 = number
            f->x[0] = (uint64_t)net_tcp_close((int)f->x[0]);
            break;
        case 0x116:         // random bytes for encryption: x0 = pointer,
                            // x1 = size. 0 = OK, otherwise there are none
            f->x[0] = (uint64_t)rng_read((void *)f->x[0], f->x[1]);
            break;
        case 0x117:         // wait for TCP connections: x0 = our port
            f->x[0] = (uint64_t)net_tcp_listen((uint32_t)f->x[0]);
            break;
        case 0x118:         // fetch a TCP connection: x0 = pointer
            f->x[0] = (uint64_t)net_tcp_accept((const struct tcp_accept *)f->x[0]);
            break;
        case 0x119:         // state of a TCP connection: x0 = pointer
            f->x[0] = (uint64_t)net_tcp_info((struct tcp_info *)f->x[0]);
            break;
        case 0x11A:         // send nothing more by TCP: x0 = number
            f->x[0] = (uint64_t)net_tcp_finish((int)f->x[0]);
            break;
        case 0x11B:         // copy all packets: x0 = bytes of each, 0 = stop
            f->x[0] = (uint64_t)net_capture_start((uint32_t)f->x[0]);
            break;
        case 0x11D:         // large screen on: x0 = pointer, see image.h
            f->x[0] = (uint64_t)large_screen((struct screen_size *)f->x[0]);
            break;
        case 0x11E:         // draw there: x0 = pointer
            bios.draw_picture((const struct picture *)f->x[0]);
            f->x[0] = 0;
            break;
        case 0x11F:         // mouse: x0 = pointer, see devices.h
            f->x[0] = (uint64_t)bios.mouse((struct mouse_event *)f->x[0]);
            break;
        case 0x11C:         // fetch a copy: x0 = pointer
            f->x[0] = (uint64_t)net_capture_next((struct net_capture *)f->x[0]);
            break;
        case 0x120:         // message of the kernel: x0 = number from 0, x1 = pointer,
                            // see log.h
            f->x[0] = (uint64_t)log_read(f->x[0], (struct log_entry *)f->x[1]);
            break;
        case 0x121:         // keyboard: x0 = number from 0, x1 = pointer
            f->x[0] = (uint64_t)keyboard_info((uint32_t)f->x[0],
                                              (struct keyboard_info *)f->x[1]);
            break;
        case 0x122:         // set a layout: x0 = name, x1 = for which keyboards
            f->x[0] = (uint64_t)keyboard_layout((const char *)f->x[0],
                                                (uint32_t)f->x[1]);
            break;
        case 0x123:         // start a program on core 1 and do not wait for it: x0 = name,
                            // x1 = parameters, x2 = environment or 0
            f->x[0] = (uint64_t)core_run((const char *)f->x[0],
                                         (const char *)f->x[1],
                                         (const char *)f->x[2]);
            break;
        case 0x124:         // what does it do? x0 = number of the core, x1 = pointer
            f->x[0] = (uint64_t)core_info((uint32_t)f->x[0],
                                          (struct core_info *)f->x[1]);
            break;
        case 0x125:         // end the program there: x0 = number of the core
            f->x[0] = (uint64_t)core_stop((uint32_t)f->x[0]);
            break;
        case 0x126:         // start a program for every visitor of a port: x0 = pointer
            {
                const struct service *s = (const struct service *)f->x[0];
                f->x[0] = (uint64_t)(s->program ? service_add(s)
                                                : service_remove(s->port));
            }
            break;
        case 0x127:         // tell about a service: x0 = number, x1 = pointer
            f->x[0] = (uint64_t)service_get((uint32_t)f->x[0],
                                            (struct service_info *)f->x[1]);
            break;
        case 0x128:         // which service am I? Returns its port, 0 = none
            f->x[0] = (uint64_t)service_port();
            break;
        case 0x130:         // restart: x0 = partition, x1 = flags, see reboot.h
            f->x[0] = (uint64_t)system_restart(f->x[0], f->x[1]);
            break;
        case 0x129:         // what does the screen show? x0 = pointer
            share_look((struct session_screen *)f->x[0]);
            f->x[0] = 0;
            break;
        case 0x12A:         // type these characters: x0 = pointer, x1 = count
            f->x[0] = (uint64_t)share_type((const char *)f->x[0], f->x[1]);
            break;
        case 0x12B:         // write a message for dmesg: x0 = subsystem, x1 = text
            log_text(LOG_NOTICE, (const char *)f->x[0], (const char *)f->x[1]);
            f->x[0] = 0;
            break;
        case 0x12C:         // about the computer: x0 = pointer, see devices.h
            system_info((struct system_info *)f->x[0]);
            f->x[0] = 0;
            break;
        case 0x12D:         // look for WLANs: x0 = pointer, x1 = how many fit there
            f->x[0] = (uint64_t)wlan_scan((struct wlan_network *)f->x[0], f->x[1]);
            break;
        case 0x12E:         // state of the WLAN: x0 = pointer
            f->x[0] = (uint64_t)wlan_state((struct wlan_state *)f->x[0]);
            break;
        case 0x12F:         // WLAN: read wpa_supplicant.conf again and connect
            f->x[0] = (uint64_t)wlan_reconfigure();
            break;
        case 0x131: {       // no access to x1 bytes from x0, as the end of the stack
            const struct slot *s = exec_slot();
            uint64_t start = f->x[0], size = f->x[1];
            f->x[0] = fork_depth() > 0 || start < s->base || start > s->base + s->size
                      || size > s->base + s->size - start
                      ? (uint64_t)ERR_INVALID
                      : (uint64_t)mmu_protect(exec_level(), start, size);
            break;
        }
        case 0x132: {       // copy the program. Returns 0 to the child and its number to
                            // the parent, there x1 is the exit code of the child
            int error = fork_start(f);
            if (error) f->x[0] = (uint64_t)error;
            break;
        }
        case 0x133:         // pipe: x0 = pointer to two int, for reading and writing
            f->x[0] = (uint64_t)file_pipe((int *)f->x[0]);
            break;
        default:            // unknown function
            f->x[0] = (uint64_t)-1;
    }
}
