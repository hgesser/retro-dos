// Retro-DOS
// usb.h: Geräte am USB finden, Sticks lesen und schreiben

#pragma once
#include <stdint.h>
#include "bios.h"
#include "xhci.h"

// Alle Geräte suchen, auch hinter Hubs. Der Controller läuft schon
void usb_scan(void);

// Aufträge an das Gerät ohne Daten
int  usb_clear_halt(struct usb_device *d, struct endpoint *e);

// ---- usbdisk.c ----

// Gerät mit Massenspeicher übernehmen, seine Endpunkte sind eingerichtet
void usbdisk_add(struct usb_device *d, uint32_t interface);
int  usbdisk_count(void);
// einen Block mit 512 Bytes übertragen, 0 = in Ordnung
int  usbdisk_read(int disk, uint32_t block, void *buf);
int  usbdisk_write(int disk, uint32_t block, const void *buf);
