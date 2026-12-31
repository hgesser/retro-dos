// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// keyb.c: show or change the layout of the USB keyboards
//
// keyb [layout [number or vendor:product]]

#include <libintl.h>
#include <stdint.h>
#include <stdio.h>
#include "bdos.h"
#include "util.h"

// The names are those of MS-DOS, the kernel knows only these. Also accept the codes of
// the countries
static const struct layout {
    const char *name, *other, *text;
} layouts[] = {
    { "us", "us", N_("United States") },
    { "uk", "gb", N_("United Kingdom") },
    { "gr", "de", N_("Germany") },
    { "fr", "fr", N_("France") },
};
#define LAYOUTS (sizeof layouts / sizeof *layouts)

static int usage(void)
{
    fprintf(stderr, _("Usage: keyb [layout [number or vendor:product]]\n"
                      "Layouts:\n"));
    for (unsigned i = 0; i < LAYOUTS; i++)
        fprintf(stderr, "  %s  %s\n", layouts[i].name, _(layouts[i].text));
    return 2;
}

static void print_layout(const char *name)
{
    for (unsigned i = 0; i < LAYOUTS; i++)
        if (equal(layouts[i].name, name))
            printf("%s (%s)", name, _(layouts[i].text));
}

static int show(void)
{
    struct keyboard_info k;
    int n = 0;
    for (; bdos_call2(0x121, n, (uint64_t)&k) == 0; n++) {
        printf(_("Keyboard %d: "), n + 1);
        print_layout(k.layout);
        if (k.american) printf(_(", now us because of Ctrl-Alt-F1"));
        printf("\n  %04x:%04x  %s %s\n", k.vendor_id, k.product_id,
               k.vendor[0] ? k.vendor : _("Unknown vendor"), k.product);
    }
    if (n == 0) printf(_("No USB keyboard is connected\n"));
    bdos_call2(0x121, KEYBOARD_NEW, (uint64_t)&k);
    printf(_("New keyboards: "));
    print_layout(k.layout);
    printf("\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 1) return show();
    if (argc > 3 || argv[1][0] == '/' || argv[1][0] == '-') return usage();

    const char *name = 0;
    for (unsigned i = 0; i < LAYOUTS; i++)
        if (equal(argv[1], layouts[i].name) || equal(argv[1], layouts[i].other))
            name = layouts[i].name;
    if (!name) {
        fprintf(stderr, _("keyb: unknown layout %s\n"), argv[1]);
        return usage();
    }

    unsigned which = 0, vendor, product;
    char rest;
    if (argc == 3) {
        if (sscanf(argv[2], "%4x:%4x%c", &vendor, &product, &rest) == 2 && vendor)
            which = vendor << 16 | product;
        else if (sscanf(argv[2], "%4u%c", &which, &rest) != 1 || which == 0)
            return usage();
    }
    int64_t r = bdos_call2(0x122, (uint64_t)name, which);
    if (r == ERR_NOT_FOUND)
        fprintf(stderr, _("keyb: there is no keyboard %u, see keyb\n"), which);
    else if (r == ERR_FULL)
        fprintf(stderr, _("keyb: too many different keyboards\n"));
    else if (r < 0)
        fprintf(stderr, _("keyb: unknown layout %s\n"), name);
    return r < 0;
}
