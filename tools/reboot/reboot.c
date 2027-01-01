// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// reboot.c: start the computer again, maybe with another system
//
// reboot [-f] [partition] [tryboot]
//   partition = start from this one, only this time
//   tryboot   = the firmware reads tryboot.txt instead of config.txt, only this time
//   -f        = do not check anything

#include <io.h>
#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "bdos.h"
#include "devices.h"
#include "reboot.h"
#include "util.h"

#define FIRST_DRIVE 3           // C:, because the firmware cannot start from A:
#define LAST_DRIVE  26

static int has_file(int drive, const char *name)
{
    char path[32];
    snprintf(path, sizeof path, "%c:\\%s", 'A' + drive - 1, name);
    int64_t h = bdos_call2(0x3D, (uint64_t)path, 0);
    if (h < 0) return 0;
    bdos_call(0x3E, h);
    return 1;
}

// Is there a drive with one of these files? partition = 0: on any partition. We do not
// know which medium the firmware takes, so one of them is enough
static int find_file(unsigned partition, const char *name, const char *other)
{
    for (int drive = FIRST_DRIVE; drive <= LAST_DRIVE; drive++) {
        struct drive_place p;
        if ((int64_t)bdos_call2(0x106, drive, (uint64_t)&p) != 0) continue;
        if (partition && p.partition != partition) continue;
        if (has_file(drive, name) || (other && has_file(drive, other))) return 1;
    }
    return 0;
}

// A program on the second core may be writing a file. Ask it to end, 1 = nothing runs
static int stop_service(void)
{
    struct core_info info;
    clock_t start = clock();
    while ((int64_t)bdos_call2(0x124, 1, (uint64_t)&info) == 0 && info.running) {
        if (clock() - start > 5 * CLOCKS_PER_SEC) {
            fprintf(stderr, _("reboot: %s does not end. \"reboot -f\" does not wait "
                              "for it\n"), info.program);
            return 0;
        }
        bdos_call(0x125, 1);
    }
    return 1;
}

static int usage(void)
{
    fprintf(stderr, _("Usage: reboot [-f] [partition] [tryboot]\n"));
    return 2;
}

int main(int argc, char **argv)
{
    unsigned long partition = 0;
    int tryboot = 0, force = 0, number = 0;

    for (int i = 1; i < argc; i++) {
        const char *s = argv[i];
        if (equal(s, "-f") || equal(s, "/f")) {
            force = 1;
        } else if (equal(s, "tryboot") || equal(s, "/tryboot")) {
            tryboot = 1;
        } else if (*s >= '0' && *s <= '9' && !number) {
            char *end;
            partition = strtoul(s, &end, 10);
            if (*end || partition > RESTART_MAX) return usage();
            number = 1;
        } else {
            return usage();
        }
    }

    if (!force) {
        bdos_call(0x103, 0);        // include what was just plugged in
        if (partition && !find_file(partition, "config.txt", 0)) {
            fprintf(stderr, _("reboot: there is no partition %u with a config.txt\n"),
                    (unsigned)partition);
            return 1;
        }
        // With autoboot.txt, tryboot can also mean another partition
        if (tryboot && !find_file(partition, "tryboot.txt", "autoboot.txt")) {
            fprintf(stderr, _("reboot: there is no tryboot.txt\n"));
            return 1;
        }
        if (!stop_service()) return 1;
    }

    printf(_("Restarting ...\n"));
    fflush(stdout);
    int64_t error = bdos_call2(0x130, partition, tryboot ? RESTART_TRYBOOT : 0);
    if (error == ERR_NOT_FOUND)
        fprintf(stderr, _("reboot: the firmware does not know tryboot\n"));
    else
        fprintf(stderr, _("reboot: the restart does not work\n"));
    return 1;
}
