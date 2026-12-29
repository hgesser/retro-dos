// Retro-DOS
// lsusb.c: Geräte am USB auflisten
//
// lsusb [-t]       -t = als Baum, mit Anschlüssen und Geschwindigkeit

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"

#define MAX_DEVICES 64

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
        case 0x01: return "Audio";
        case 0x02: return "Kommunikation";
        case 0x03: return "Eingabegerät";
        case 0x06: return "Kamera";
        case 0x07: return "Drucker";
        case 0x08: return "Massenspeicher";
        case 0x09: return "Hub";
        case 0x0E: return "Video";
        case 0xE0: return "Funk";
        default:   return "Sonstiges";
    }
}

static void print_name(const struct usb_info *d)
{
    printf("%s %s\n", d->vendor[0]  ? d->vendor  : "Unbekannter Hersteller",
                      d->product[0] ? d->product : "Unbekanntes Gerät");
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

// Das Gerät, das an diesem Hub hinter dem Anschluss port als nächstes
// kommt, 0 = keines mehr. hub = 0 ist der Controller selbst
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

// lines sind die senkrechten Striche der Ebenen darüber
static void print_tree(uint32_t bus, uint32_t hub, const char *lines)
{
    const struct usb_info *d = next_on(bus, hub, 0), *next;
    for (; d; d = next) {
        char deeper[64];
        next = next_on(bus, hub, d->port);
        printf("%s%s Anschluss %u: Gerät %u, %s", lines, next ? "├──" : "└──",
               d->port, d->number, class_name(d->class));
        if (d->ports) printf(" mit %u Anschlüssen", d->ports);
        if (d->speed >= 1000000)    printf(", %u GBit/s", d->speed / 1000000);
        else if (d->speed == 1500)  printf(", 1,5 MBit/s");
        else if (d->speed)          printf(", %u MBit/s", d->speed / 1000);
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
            fprintf(stderr, "Aufruf: lsusb [-t]\n");
            return 2;
        }
    }

    bdos_call(0x103, 0);            // eben Eingestecktes soll dabei sein
    while (count < MAX_DEVICES
           && (int64_t)bdos_call2(0x105, count, (uint64_t)&devices[count])
              == 0)
        count++;
    if (count == 0) {
        fprintf(stderr, "lsusb: keine USB-Geräte gefunden\n");
        return 1;
    }
    qsort(devices, count, sizeof devices[0], compare);

    if (!tree) {
        print_list();
        return 0;
    }
    for (uint32_t bus = 1; bus <= 2; bus++) {
        if (!next_on(bus, 0, 0)) continue;
        printf("Bus %03u (USB %s)\n", bus, bus == 1 ? "2" : "3");
        print_tree(bus, 0, "");
    }
    return 0;
}
