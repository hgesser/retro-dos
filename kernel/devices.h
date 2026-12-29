// Retro-DOS
// devices.h: Auskunft über Geräte und Laufwerke, für lspci, lsusb und df

#pragma once
#include <stdint.h>

#define DEVICE_NAME 96          // Platz für einen Namen mit Ende-Null

// Funktion 104h, Texte sind leer, wenn sie nicht in pci.ids stehen
struct pci_info {
    uint32_t bus, device, function;
    uint32_t vendor_id, device_id;
    uint32_t class;             // Klasse und Unterklasse, je 8 Bits
    uint32_t revision;
    char     class_name[DEVICE_NAME];
    char     vendor[DEVICE_NAME];
    char     name[DEVICE_NAME];
};

// Funktion 105h, Texte aus usb.ids oder vom Gerät selbst
struct usb_info {
    uint32_t bus;               // 1 = USB 2 und älter, 2 = USB 3
    uint32_t number;            // Nummer des Geräts, ab 1
    uint32_t vendor_id, product_id;
    uint32_t class;             // 3 = Eingabe, 8 = Massenspeicher, 9 = Hub
    uint32_t speed;             // in kBit/s
    uint32_t hub;               // Nummer des Hubs davor, 0 = keiner
    uint32_t port;              // dort an diesem Anschluss, ab 1
    uint32_t ports;             // bei einem Hub: Zahl seiner Anschlüsse
    char     vendor[DEVICE_NAME];
    char     product[DEVICE_NAME];
};

// Funktion 106h: Wo liegt ein Laufwerk?
#define PLACE_RAMDISK 0
#define PLACE_SD      1
#define PLACE_USB     2
struct drive_place {
    uint32_t type;              // PLACE_...
    uint32_t device;            // nur USB: Nummer des Geräts
    uint32_t slot;              // Schacht eines Kartenlesers, 0 = keiner
    uint32_t partition;         // 0 = Datenträger ohne Partitionen
};
