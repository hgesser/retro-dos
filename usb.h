// Retro-DOS
// usb.h: Geräte am USB finden, Sticks lesen und schreiben

#pragma once
#include <stdint.h>
#include "bios.h"
#include "xhci.h"

// Alle Geräte suchen, auch hinter Hubs. Der Controller läuft schon
void usb_scan(void);
// Nachsehen, ob etwas eingesteckt oder abgezogen wurde
void usb_poll(void);
// Auskunft über das Gerät Nummer n in der Liste, ab 0. -1 = Ende
int  usb_device_info(uint32_t n, struct usb_info *info);

// Aufträge an das Gerät ohne Daten
int  usb_clear_halt(struct usb_device *d, struct endpoint *e);

// ---- usbdisk.c ----

// Gerät mit Massenspeicher übernehmen, auch mehrere Karten in einem Leser, seine Endpunkte sind eingerichtet
void usbdisk_add(struct usb_device *d, uint32_t interface);
void usbdisk_remove(struct usb_device *d);
void usbdisk_poll(void);        // Karten in Lesern gewechselt?
// Nummer des Mediums, jedes neue bekommt eine andere. 0 = keines da
uint32_t usbdisk_medium(int disk);
// Nummer des Geräts und in einem Kartenleser der Schacht ab 1, sonst 0
int  usbdisk_where(int disk, uint32_t *device);
// einen Block mit 512 Bytes übertragen, 0 = in Ordnung
int  usbdisk_read(int disk, uint32_t block, void *buf);
int  usbdisk_write(int disk, uint32_t block, const void *buf);
