// Retro-DOS
// usbkbd.h: USB-Tastatur. Sie liefert dieselben Zeichen wie ein Terminal
// an der seriellen Schnittstelle, Sondertasten also als ESC-Folgen

#pragma once
#include <stdint.h>
#include "xhci.h"

// Tastatur übernehmen, ihr Endpunkt d->in ist eingerichtet
void keyboard_add(struct usb_device *d, uint32_t interface,
                  uint32_t max_packet);
void keyboard_remove(struct usb_device *d);     // abgezogen

int  keyboard_ready(void);      // liegt ein Zeichen bereit?
char keyboard_read(void);       // nur aufrufen, wenn eines bereitliegt
