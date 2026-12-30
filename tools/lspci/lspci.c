// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// lspci.c: list devices on the PCI bus
//
// lspci [-n | -nn]     -n = numbers instead of names, -nn = both

#include <libintl.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"

int main(int argc, char **argv)
{
    static struct pci_info p;
    int names = 1, numbers = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0) {
            // "-n -n" means the same as "-nn"
            names   = numbers;
            numbers = 1;
        } else if (strcmp(argv[i], "-nn") == 0) {
            names = numbers = 1;
        } else {
            fprintf(stderr, _("Usage: lspci [-n | -nn]\n"));
            return 2;
        }
    }

    unsigned n = 0;
    for (; (int64_t)bdos_call2(0x104, n, (uint64_t)&p) == 0; n++) {
        printf("%02x:%02x.%x ", p.bus, p.device, p.function);
        if (!names) {
            printf("%04x: %04x:%04x", p.class_id, p.vendor_id, p.device_id);
        } else {
            printf("%s", p.class_name[0] ? p.class_name : _("Class"));
            if (numbers || !p.class_name[0]) printf(" [%04x]", p.class_id);
            printf(": %s %s",
                   p.vendor[0] ? p.vendor : _("Unknown vendor"),
                   p.name[0]   ? p.name   : _("Unknown device"));
            if (numbers || !p.name[0])
                printf(" [%04x:%04x]", p.vendor_id, p.device_id);
        }
        if (p.revision) printf(" (rev %02x)", p.revision);
        printf("\n");
    }
    if (n == 0) {
        fprintf(stderr, _("lspci: no PCI devices found\n"));
        return 1;
    }
    return 0;
}
