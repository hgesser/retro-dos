// Retro-DOS
// usbdisk.c: USB-Sticks und Kartenleser. Sie verstehen SCSI-Befehle, jeder in drei
// Schritten: Umschlag mit dem Befehl (31 Bytes), Daten, Quittung (13 Bytes)

#include "bios.h"
#include "mmu.h"
#include "timer.h"
#include "usb.h"

#define BLOCK 512

struct disk {
    struct usb_device *device;
    uint32_t interface;
    uint32_t unit;                  // Schacht eines Kartenlesers, ab 0
    int      units;                 // so viele hat das Gerät
    uint32_t blocks;                // Zahl der Blöcke
    int      gone;                  // antwortet nicht mehr
    uint32_t medium;                // Nummer des Mediums, 0 = keines
    int      unusable;              // eingelegt, aber nicht zu gebrauchen
};

static struct disk disks[USB_DISKS];    // device = 0: frei
static uint32_t    last_medium = 0;
static uint32_t    tag = 0;         // Nummer des Befehls

// Speicher für den Controller. data liegt in einer eigenen Seite
static FOR_DEVICES(4096) uint8_t data[BLOCK];
static FOR_DEVICES(64)   uint8_t envelope[31];
static FOR_DEVICES(64)   uint8_t receipt[13];

#define TEST_READY    0x00
#define REQUEST_SENSE 0x03
#define READ_CAPACITY 0x25
#define READ_BLOCKS   0x28
#define WRITE_BLOCKS  0x2A

// So ernst ist ein Fehler
#define FAILED   -1                 // Befehl ging schief, Stick antwortet
#define CONFUSED -2                 // Ablauf gestört

static uint32_t get32le(const uint8_t *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint32_t get32be(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

static void put32le(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++, v >>= 8) p[i] = v;
}

static void lose(struct disk *k)
{
    k->gone   = 1;
    k->medium = 0;
}

// Ablauf von vorn beginnen. Wer darauf gar nicht antwortet, ist weg
static void recover(struct disk *k)
{
    struct usb_device *d = k->device;
    if (xhci_control(d, 0x21, 0xFF, 0, k->interface, 0, 0) == USB_ERROR) {
        lose(k);
        return;
    }
    usb_clear_halt(d, &d->in);
    usb_clear_halt(d, &d->out);
}

// Befehl mit n Bytes in data ausführen, 0 = in Ordnung. argument ist die
// Blocknummer
static int scsi(struct disk *k, uint32_t operation, uint32_t argument,
                int in, uint32_t n)
{
    struct usb_device *d = k->device;
    for (unsigned i = 0; i < sizeof envelope; i++) envelope[i] = 0;
    put32le(&envelope[0], 0x43425355);              // "USBC"
    put32le(&envelope[4], ++tag);
    put32le(&envelope[8], n);
    envelope[12] = in ? 0x80 : 0;
    envelope[13] = k->unit;
    envelope[14] = 10;                              // Länge des Befehls
    uint8_t *c = &envelope[15];
    c[0] = operation;
    if (operation == REQUEST_SENSE) {
        envelope[14] = 6;
        c[4] = n;
    } else if (operation == TEST_READY) {
        envelope[14] = 6;
    } else if (operation != READ_CAPACITY) {
        for (int i = 0; i < 4; i++) c[2 + i] = argument >> (24 - 8 * i);
        c[8] = n / BLOCK;
    }

    if (xhci_bulk(d, &d->out, envelope, 31, 5000) != 31) return CONFUSED;

    int moved = 0;
    if (n > 0) {
        struct endpoint *e = in ? &d->in : &d->out;
        moved = xhci_bulk(d, e, data, n, 10000);
        if (moved == USB_ERROR) return CONFUSED;
        if (moved == USB_STALL) {                   // Quittung kommt trotzdem
            usb_clear_halt(d, e);
            moved = 0;
        }
    }

    int r = xhci_bulk(d, &d->in, receipt, 13, 10000);
    if (r == USB_STALL) {
        usb_clear_halt(d, &d->in);
        r = xhci_bulk(d, &d->in, receipt, 13, 10000);
    }
    if (r != 13 || get32le(&receipt[0]) != 0x53425355       // "USBS"
        || get32le(&receipt[4]) != tag || receipt[12] > 1)
        return CONFUSED;
    if (receipt[12] != 0) return FAILED;
    return operation == REQUEST_SENSE || moved == (int)n ? 0 : FAILED;
}

#define NO_MEDIUM -3                // Schacht ist leer
#define CHANGED   -4                // es liegt ein anderes darin

// Nach FAILED fragen, was los war. Vorher nimmt mancher Stick nichts Neues an
static int reason(struct disk *k)
{
    if (scsi(k, REQUEST_SENSE, 0, 1, 18) != 0) return FAILED;
    switch (data[12]) {
        case 0x3A:                  // kein Medium
        case 0x25: return NO_MEDIUM;    // diesen Schacht gibt es gar nicht
        case 0x28: return CHANGED;
    }
    return FAILED;
}

// mit Wiederholung
static int run(struct disk *k, uint32_t operation, uint32_t argument,
               int in, uint32_t n)
{
    for (int i = 0; i < 3; i++) {
        // Nicht erst auf eine Antwort warten, wenn nichts mehr steckt
        if (!xhci_connected(k->device->root_port)) lose(k);
        if (k->gone) return -1;
        int r = scsi(k, operation, argument, in, n);
        if (r == 0) return 0;
        if (r == CONFUSED) {
            recover(k);
        } else {
            r = reason(k);
            if (r == NO_MEDIUM || r == CHANGED) {
                // Was über das alte Medium bekannt war, gilt nicht mehr
                k->medium = 0;
                return -1;
            }
        }
        // Beim Schreiben liegt der Block noch in data, REQUEST_SENSE hat
        // ihn aber überschrieben. Darum wiederholt das der Aufrufer
        if (n > 0 && !in) return -1;
    }
    return -1;
}

// Nach dem Einschalten ist ein Stick oft noch nicht bereit. Ein leerer
// Schacht wird es nie
static int wait_ready(struct disk *k)
{
    uint64_t start = micros();
    int empty = 0;
    for (;;) {
        int r = scsi(k, TEST_READY, 0, 0, 0);
        if (r == 0) return 0;
        if (r == CONFUSED) recover(k);
        else if (reason(k) == NO_MEDIUM && ++empty == 3)
            return NO_MEDIUM;                       // dreimal, zur Sicherheit
        if (k->gone || micros() - start > 3000000) return FAILED;
        wait(100000);
    }
}

static void message(const struct disk *k, const char *s)
{
    print("USB-Gerät ");  print_decimal(k->device->slot);
    if (k->units > 1) {
        print(", Schacht ");  print_decimal(k->unit + 1);
    }
    print(s);
}

// Größe eines neuen Mediums lesen
static void start_medium(struct disk *k)
{
    if (run(k, READ_CAPACITY, 0, 1, 8) != 0) return;    // nächstes Mal wieder
    if (get32be(&data[4]) != BLOCK) {
        message(k, ": keine Blöcke mit 512 Bytes\r\n");
        k->unusable = 1;
        return;
    }
    k->blocks = get32be(&data[0]);                  // Nummer des letzten
    if (k->blocks != 0xFFFFFFFF) k->blocks++;
    k->medium = ++last_medium;
}

void usbdisk_add(struct usb_device *d, uint32_t interface)
{
    // Höchste Nummer eines Schachts. Viele Sticks lehnen die Frage ab
    int units = 1;
    if (xhci_control(d, 0xA1, 0xFE, 0, interface, data, 1) == 1
        && data[0] < 16)
        units = data[0] + 1;

    for (int i = 0; i < units; i++) {
        struct disk *k = disks;
        while (k < disks + USB_DISKS && k->device) k++;
        if (k == disks + USB_DISKS) {
            print("USB: zu viele Datenträger.\r\n");
            return;
        }
        *k = (struct disk){ .device = d, .interface = interface,
                            .unit = i, .units = units };
        int r = wait_ready(k);
        if (r == 0) {
            start_medium(k);
            continue;
        }
        message(k, r == NO_MEDIUM ? ": kein Medium eingelegt\r\n"
                                  : ": Speicher ist nicht bereit\r\n");
        if (k->gone) return;
    }
}

void usbdisk_remove(struct usb_device *d)
{
    for (int i = 0; i < USB_DISKS; i++)
        if (disks[i].device == d) disks[i] = (struct disk){ 0 };
}

// Kartenleser melden sich nicht, wenn jemand die Karte wechselt. Also fragen
void usbdisk_poll(void)
{
    for (struct disk *k = disks; k < disks + USB_DISKS; k++) {
        if (!k->device || k->gone) continue;
        int r = scsi(k, TEST_READY, 0, 0, 0);
        if (r == FAILED) r = reason(k);
        if (r == CONFUSED) recover(k);
        if (r == NO_MEDIUM || r == CHANGED) k->medium = k->unusable = 0;
        if (r == 0 && !k->medium && !k->unusable) start_medium(k);
    }
}

uint32_t usbdisk_medium(int disk)
{
    return disk >= 0 && disk < USB_DISKS ? disks[disk].medium : 0;
}

int usbdisk_where(int disk, uint32_t *device)
{
    const struct disk *k = &disks[disk];
    *device = k->device ? k->device->slot : 0;
    return k->units > 1 ? k->unit + 1 : 0;
}

int usbdisk_read(int disk, uint32_t block, void *buf)
{
    if (!usbdisk_medium(disk) || block >= disks[disk].blocks) return -1;
    if (run(&disks[disk], READ_BLOCKS, block, 1, BLOCK) != 0) return -1;
    uint8_t *p = buf;
    for (int i = 0; i < BLOCK; i++) p[i] = data[i];
    return 0;
}

int usbdisk_write(int disk, uint32_t block, const void *buf)
{
    if (!usbdisk_medium(disk) || block >= disks[disk].blocks) return -1;
    const uint8_t *p = buf;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < BLOCK; j++) data[j] = p[j];
        if (run(&disks[disk], WRITE_BLOCKS, block, 0, BLOCK) == 0) return 0;
        if (!usbdisk_medium(disk)) break;           // gewechselt
    }
    return -1;
}
