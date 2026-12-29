// Retro-DOS
// bios.h

#pragma once
#include <stdint.h>
#include "devices.h"
#include "image.h"

// Gerätenummern für read_block
#define DEV_RAMDISK 0
#define DEV_SD      1
#define DEV_USB     2           // erster USB-Datenträger, weitere folgen
#define USB_DISKS   32          // so viele höchstens

struct bios {
    void (*conout)(char c);
    char (*conin)(void);
    int  (*conready)(void);     // 1 = conin hat ein Zeichen und wartet nicht
    void (*init)(void);         // Schnittstelle und Bildschirm
    void (*find_devices)(void); // SD-Karte, PCI und USB, listet alles auf
    // Nachsehen, ob Datenträger gekommen oder gegangen sind
    void (*poll_devices)(void);
    // Nummer des Mediums, jedes neue bekommt eine andere. 0 = keines da
    uint32_t (*medium)(int dev);
    // Auskunft über das Gerät Nummer n in der Liste, ab 0. -1 = Ende
    int  (*pci_device)(uint32_t n, struct pci_info *info);
    int  (*usb_device)(uint32_t n, struct usb_info *info);
    // Speicher, den Kernel, Programme und RAM-Disk nicht brauchen
    void (*free_memory)(uint64_t *start, uint64_t *end);
    int  (*read_block)(int dev, uint32_t block, void *buf);  // 0 = in Ordnung
    int  (*write_block)(int dev, uint32_t block, const void *buf);
    int  (*column)(void);       // Spalte des Cursors, 80 = Zeile ist voll
    int  (*graphics)(int on);   // Grafik an oder aus, liefert den alten Wert
    void (*draw)(const struct image *image);    // nur bei Grafik
    int  (*read_text)(uint16_t *cells);         // Text vom Bildschirm holen
};

extern const struct bios bios;

// Register lesen, das es vielleicht nicht gibt: 1 = gelesen, 0 = nicht da
int probe_read(uintptr_t address, uint32_t *value);

// Meldungen des Kernels. Läuft gerade ein Programm, würden sie dessen
// Bildschirm stören. Mit print_later(1) sammeln wir sie darum und zeigen
// sie, sobald COMMAND.COM auf einen Befehl wartet
void print_later(int on);
int  print_waiting(void);       // liegt etwas bereit?
void print_collected(void);     // und jetzt zeigen
void print(const char *s);
void print_hex(uint32_t v);                 // immer 8 Stellen
void print_digits(uint32_t v, int digits);  // hexadezimal, klein
void print_decimal(uint32_t v);              // dezimal


