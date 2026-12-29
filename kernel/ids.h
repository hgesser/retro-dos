// Retro-DOS
// ids.h: Namen zu den Nummern von PCI- und USB-Geräten, aus den Dateien
// a:\dos\pci.ids und a:\dos\usb.ids

#pragma once
#include <stdint.h>
#include "devices.h"

#define IDS_PCI 0
#define IDS_USB 1

#define IDS_NAME DEVICE_NAME    // Platz für einen Namen mit Ende-Null

// Namen von Hersteller und Gerät, leer = steht nicht in der Datei
void ids_device(int database, uint32_t vendor, uint32_t device,
                char *vendor_name, char *device_name);
// Name einer Geräteklasse. Kennt die Datei die Unterklasse nicht, ist es
// der Name der Klasse
void ids_class(int database, uint32_t class, uint32_t subclass, char *name);
