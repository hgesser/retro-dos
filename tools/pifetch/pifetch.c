// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// pifetch.c: show the most important facts about the computer next to a logo
//
// pifetch [-n]
//   -n = without the logo

#include <io.h>
#include <libintl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"
#include "version.h"

#define LOGO_WIDTH 24               // with the gap behind it
#define NAME_WIDTH 13
#define SCREEN_WIDTH 80
#define DRIVES 26

#define RED   "\x1b[1;31m"
#define GREEN "\x1b[1;32m"
#define WHITE "\x1b[1;37m"
#define USUAL "\x1b[0m"

static const char *const logo[] = {
    "   ▄█████████████████",
    " ▄█████████████████▀",
    "▄█▀  ███     ███",
    "     ███     ███",
    "     ███     ███",
    "    ▄██▌     ███",
    "    ███      ███   ▄",
    "   ███▌      ▐██▄▄██",
    "   ▀█▀        ▀███▀",
    "",
    "  R e t r o - D O S",
};
#define LOGO_LINES ((int)(sizeof logo / sizeof *logo))
#define LOGO_NAME  (LOGO_LINES - 1) // this line has another color

static int with_logo = 1, colors;
static int row = 0;

static const char *color(const char *code)
{
    return colors ? code : "";
}

static void print_logo(void)
{
    const char *s = row < LOGO_LINES ? logo[row] : "";
    if (with_logo)
        printf("%s%-*s%s", color(row == LOGO_NAME ? WHITE : RED), LOGO_WIDTH, s, color(USUAL));
    row++;
}

// One line: name and value. What does not fit on the screen is cut off, otherwise the
// next line of the logo would be in the wrong place
static void line(const char *name, const char *format, ...)
{
    char value[160];
    va_list args;
    va_start(args, format);
    vsnprintf(value, sizeof value, format, args);
    va_end(args);

    int room = SCREEN_WIDTH - 1 - NAME_WIDTH - (with_logo ? LOGO_WIDTH : 0);
    print_logo();
    printf("%s%-*s%s%.*s\n", color(GREEN), NAME_WIDTH, name, color(USUAL), room, value);
}

// ---- Values ----

// The revision has bit fields: 0-3 revision of the board, 4-11 type, 12-15 processor,
// 20-22 memory. Only very old models, which we do not support, have bit 23 = 0
static const char *model_name(uint32_t revision)
{
    switch (revision >> 4 & 0xFF) {
        case 0x11: return "4B";
        case 0x13: return "400";
        case 0x14: return "Compute Module 4";
        case 0x15: return "Compute Module 4S";
        case 0x17: return "5";
        case 0x18: return "Compute Module 5";
        case 0x19: return "500";
        case 0x1A: return "Compute Module 5 Lite";
    }
    return 0;
}

static void show_model(uint32_t revision)
{
    const char *name = model_name(revision);
    if (!(revision >> 23 & 1))
        line(_("Model"), "Raspberry Pi");
    else if (name)
        line(_("Model"), "Raspberry Pi %s, Rev 1.%u", name, revision & 15);
    else
        line(_("Model"), "Raspberry Pi (%x)", revision);
}

static void show_processor(const struct system_info *s)
{
    const char *chip = "", *core = "ARM";
    if (s->revision >> 23 & 1)
        chip = (s->revision >> 12 & 15) == 3 ? "BCM2711, " :
               (s->revision >> 12 & 15) == 4 ? "BCM2712, " : "";
    if (s->processor >> 24 == 0x41) {           // made by ARM
        uint32_t part = s->processor >> 4 & 0xFFF;
        core = part == 0xD08 ? "ARM Cortex-A72" : part == 0xD0B ? "ARM Cortex-A76" : core;
    }
    line(_("Processor"), "%s%s", chip, core);
    line(_("Cores"), _("%u, Retro-DOS uses %u"), s->cores, s->cores_used);
}

static unsigned mhz(uint32_t hz)
{
    return (hz + 500000) / 1000000;
}

static void show_clock(const struct system_info *s)
{
    unsigned now = mhz(s->clock), most = mhz(s->clock_max);
    if (!now) return;
    // The measurement is not exact
    if (most > now + now / 50)
        line(_("Clock"), _("%u MHz, at most %u MHz"), now, most);
    else
        line(_("Clock"), "%u MHz", now);
}

// 1536 MB -> "1.5 GB"
static const char *size_text(char *s, size_t room, uint64_t bytes)
{
    static const char units[] = "KMGT";
    int unit = 0;
    uint64_t tenths = (bytes * 10 + 512) / 1024;
    while (tenths >= 10240 && units[unit + 1]) {
        tenths = (tenths + 512) / 1024;
        unit++;
    }
    if (tenths < 1000 && tenths % 10)
        snprintf(s, room, _("%u.%u %cB"), (unsigned)tenths / 10, (unsigned)tenths % 10,
                 units[unit]);
    else
        snprintf(s, room, "%u %cB", (unsigned)(tenths + 5) / 10, units[unit]);
    return s;
}

static void show_memory(const struct system_info *s)
{
    char all[24], left[24];
    size_text(left, sizeof left, s->memory - s->memory_used);
    if (s->revision >> 23 & 1)
        line(_("Memory"), _("%s, %s free for programs"),
             size_text(all, sizeof all, (256ull << 20) << (s->revision >> 20 & 7)), left);
    else
        line(_("Memory"), _("%s free for programs"), left);
}

static void show_uptime(uint64_t us)
{
    unsigned minutes = us / 60000000, hours = minutes / 60;
    if (hours >= 24)
        line(_("Uptime"), _("%u d %u h %u min"), hours / 24, hours % 24, minutes % 60);
    else if (hours)
        line(_("Uptime"), _("%u h %u min"), hours, minutes % 60);
    else
        line(_("Uptime"), _("%u min %u s"), minutes, (unsigned)(us / 1000000 % 60));
}

static void show_network(void)
{
    static struct net_info net;
    for (unsigned n = 0; (int64_t)bdos_call2(0x10A, n, (uint64_t)&net) == 0; n++) {
        const uint8_t *ip = net.ip;
        if (net.phy_address == NET_WLAN && net.state != NET_UP) continue;
        if (net.state != NET_UP)
            line(_("Network"), "%s", _("not connected"));
        else if (!(ip[0] | ip[1] | ip[2] | ip[3]))
            line(_("Network"), _("no address yet, %u Mbit/s"), net.speed);
        else
            line(_("Network"), _("%u.%u.%u.%u, %u Mbit/s"), ip[0], ip[1], ip[2], ip[3],
                 net.speed);
    }
}

static const char *medium(int drive)
{
    struct drive_place p;
    if ((int64_t)bdos_call2(0x106, drive, (uint64_t)&p) != 0) return "";
    return p.type == PLACE_RAMDISK ? _("RAM disk") : p.type == PLACE_SD ? _("SD card") : "USB";
}

static void show_drives(void)
{
    struct drive_info info;
    char name[24], used[24], total[24];

    bdos_call(0x103, 0);            // include what was just plugged in
    for (int drive = 1; drive <= DRIVES; drive++) {
        if ((int64_t)bdos_call2(0x36, drive, (uint64_t)&info) < 0) continue;
        uint64_t taken = info.total - info.free;
        snprintf(name, sizeof name, _("Drive %c:"), 'A' + drive - 1);
        line(name, _("%s, %s of %s (%u%%)"), medium(drive),
             size_text(used, sizeof used, taken), size_text(total, sizeof total, info.total),
             info.total ? (unsigned)((taken * 100 + info.total - 1) / info.total) : 0);
    }
}

int main(int argc, char **argv)
{
    static struct system_info s;

    if (argc == 2 && strcmp(argv[1], "-n") == 0) {
        with_logo = 0;
    } else if (argc > 1) {
        fprintf(stderr, _("Usage: pifetch [-n]\n"));
        return 2;
    }
    if ((int64_t)bdos_call(0x12C, (uint64_t)&s) != 0) {
        fprintf(stderr, _("pifetch: the kernel is too old\n"));
        return 1;
    }
    colors = isatty(HANDLE_OUT);

    line(_("System"), "%s %s", OS_NAME, OS_VERSION);
    show_model(s.revision);
    show_processor(&s);
    show_clock(&s);
    if (s.temperature) {
        unsigned tenths = (s.temperature + 50) / 100;
        char number[16];
        snprintf(number, sizeof number, _("%u.%u"), tenths / 10, tenths % 10);
        line(_("Temperature"), "%s °C", number);
    }
    show_memory(&s);
    if (s.width) line(_("Screen"), _("%u x %u pixels"), s.width, s.height);
    show_uptime(s.uptime);
    show_network();
    show_drives();
    while (with_logo && row < LOGO_LINES) {
        print_logo();
        printf("\n");
    }
    return 0;
}
