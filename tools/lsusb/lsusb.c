// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// lsusb.c: list USB devices
//
// lsusb [-t]       -t = as a tree, with ports and speed

#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"

#define MAX_DEVICES 64
#define BUSES       4           // the Pi 5 has two controllers with two each

static struct usb_info devices[MAX_DEVICES];
static int count = 0;

static int compare(const void *a, const void *b)
{
    const struct usb_info *x = a, *y = b;
    if (x->bus != y->bus) return x->bus < y->bus ? -1 : 1;
    return x->number < y->number ? -1 : x->number > y->number;
}

static const char *class_name(uint32_t class)
{
    switch (class) {
        case 0x01: return _("Audio");
        case 0x02: return _("Communication");
        case 0x03: return _("Input device");
        case 0x06: return _("Camera");
        case 0x07: return _("Printer");
        case 0x08: return _("Mass storage");
        case 0x09: return _("Hub");
        case 0x0E: return _("Video");
        case 0xE0: return _("Wireless");
        default:   return _("Other");
    }
}

static void print_name(const struct usb_info *d)
{
    printf("%s %s\n", d->vendor[0]  ? d->vendor  : _("Unknown vendor"),
                      d->product[0] ? d->product : _("Unknown device"));
}

static void print_list(void)
{
    for (int i = 0; i < count; i++) {
        const struct usb_info *d = &devices[i];
        printf("Bus %03u Device %03u: ID %04x:%04x ", d->bus, d->number,
               d->vendor_id, d->product_id);
        print_name(d);
    }
}

// The next device after port on this hub, 0 = no more. hub = 0 is the
// controller itself
static const struct usb_info *next_on(uint32_t bus, uint32_t hub,
                                      uint32_t port)
{
    const struct usb_info *best = 0;
    for (int i = 0; i < count; i++) {
        const struct usb_info *d = &devices[i];
        if (d->bus == bus && d->hub == hub && d->port > port
            && (!best || d->port < best->port))
            best = d;
    }
    return best;
}

// lines are the vertical lines of the levels above
static void print_tree(uint32_t bus, uint32_t hub, const char *lines)
{
    const struct usb_info *d = next_on(bus, hub, 0), *next;
    for (; d; d = next) {
        char deeper[64];
        next = next_on(bus, hub, d->port);
        printf(_("%s%s Port %u: Device %u, %s"), lines, next ? "├──" : "└──",
               d->port, d->number, class_name(d->class_id));
        if (d->ports) printf(_(" with %u ports"), d->ports);
        if (d->speed >= 1000000)    printf(_(", %u Gbit/s"), d->speed / 1000000);
        else if (d->speed == 1500)  printf(_(", 1.5 Mbit/s"));
        else if (d->speed)          printf(_(", %u Mbit/s"), d->speed / 1000);
        printf("\n%s%s   ", lines, next ? "│" : " ");
        printf("%s   ", d->ports && next_on(bus, d->number, 0) ? "│" : " ");
        print_name(d);
        snprintf(deeper, sizeof deeper, "%s%s   ", lines, next ? "│" : " ");
        print_tree(bus, d->number, deeper);
    }
}

int main(int argc, char **argv)
{
    int tree = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-t") == 0) {
            tree = 1;
        } else {
            fprintf(stderr, _("Usage: lsusb [-t]\n"));
            return 2;
        }
    }

    bdos_call(0x103, 0);            // include what was just plugged in
    while (count < MAX_DEVICES
           && (int64_t)bdos_call2(0x105, count, (uint64_t)&devices[count])
              == 0)
        count++;
    if (count == 0) {
        fprintf(stderr, _("lsusb: no USB devices found\n"));
        return 1;
    }
    qsort(devices, count, sizeof devices[0], compare);

    if (!tree) {
        print_list();
        return 0;
    }
    for (uint32_t bus = 1; bus <= BUSES; bus++) {
        if (!next_on(bus, 0, 0)) continue;
        printf("Bus %03u (USB %s)\n", bus, bus % 2 ? "2" : "3");
        print_tree(bus, 0, "");
    }
    return 0;
}
