// Retro-DOS
// xhci.h: USB-Controller nach dem xHCI-Standard

#pragma once
#include <stdint.h>
#include "devices.h"

// Geschwindigkeiten, Nummern wie im Standard
#define USB_FULL  1             // 12 MBit/s
#define USB_LOW   2             // 1,5 MBit/s
#define USB_HIGH  3             // 480 MBit/s
#define USB_SUPER 4             // ab 5 GBit/s

// Ein Auftrag an den Controller: 16 Bytes. Aufträge stehen in einem Ring,
// am Ende führt ein Verweis zurück an den Anfang
struct trb {
    uint32_t low, high;         // meist eine Adresse
    uint32_t status;
    uint32_t control;           // Art des Auftrags, Bit 0 = gültig
};

struct ring {
    struct trb *trbs;
    uint32_t next;              // hier kommt der nächste Auftrag hin
    uint32_t cycle;             // so sieht Bit 0 in dieser Runde aus
};

// Ein Endpunkt ist ein Kanal zum Gerät
struct endpoint {
    struct ring ring;
    uint32_t index;             // Nummer beim Controller, 0 = unbenutzt
    uint32_t address;           // Nummer beim Gerät, Bit 7 = zu uns
    uint64_t last;              // Adresse des letzten Auftrags
    int      done;              // fertig, dann gelten code und left
    uint32_t code;
    uint32_t left;              // so viele Bytes fehlten
    // Nur bei xhci_listen: wird für jedes eintreffende Paket aufgerufen
    void   (*report)(struct endpoint *e, const uint8_t *data, uint32_t n);
    int      failed;            // Fehler, der Endpunkt steht still
};

struct usb_device {
    uint32_t slot;              // Nummer beim Controller, 0 = frei
    uint32_t speed;
    uint32_t root_port;         // Anschluss am Controller, ab 1
    uint32_t route;             // Weg über Hubs, 4 Bits pro Hub
    uint32_t depth;             // Zahl der Hubs dazwischen
    // Für langsame Geräte übersetzt der nächste schnelle Hub
    uint32_t tt_slot, tt_port;
    uint32_t id;                // Hersteller und Gerät
    uint32_t class;             // 3 = Eingabe, 8 = Massenspeicher, 9 = Hub
    char     vendor[DEVICE_NAME], product[DEVICE_NAME];
    struct usb_device *hub;     // hängt an diesem Hub, 0 = am Controller
    uint32_t port;              // und dort an diesem Anschluss
    uint32_t ports;             // nur bei Hubs: Zahl der Anschlüsse
    struct endpoint control, in, out;
};

#define USB_ERROR -1
#define USB_STALL -2            // Gerät lehnt ab

// Controller starten, base = Adresse seiner Register, 0 = in Ordnung
int  xhci_init(uintptr_t base);
int  xhci_ports(void);
int  xhci_connected(int port);  // steckt etwas im Anschluss (ab 1)?
// Wurde dort seit dem letzten Aufruf etwas eingesteckt oder abgezogen?
int  xhci_port_changed(int port);
// Anschluss zurücksetzen, liefert die Geschwindigkeit, 0 = Fehler
uint32_t xhci_reset_port(int port);

// Gerät anmelden, speed, root_port und so weiter sind schon eingetragen
int  xhci_add_device(struct usb_device *d);
void xhci_remove_device(struct usb_device *d);
int  xhci_set_control_size(struct usb_device *d, uint32_t max_packet);
int  xhci_set_hub(struct usb_device *d, uint32_t ports, uint32_t think_time);
// Bulk-Endpunkt einrichten, e ist d->in oder d->out
int  xhci_add_bulk(struct usb_device *d, struct endpoint *e,
                   uint32_t address, uint32_t max_packet, uint32_t burst);

// Interrupt-Endpunkt d->in einrichten, interval wie in der Beschreibung
int  xhci_add_interrupt(struct usb_device *d, uint32_t address,
                        uint32_t max_packet, uint32_t interval);

// Auf Pakete warten, ohne anzuhalten: count Puffer im Abstand von size
// Bytes stehen bereit und werden nach jedem Paket wieder benutzt. Nach
// einem Fehler noch einmal aufrufen
void xhci_listen(struct usb_device *d, struct endpoint *e, void *buffers,
                 uint32_t count, uint32_t size, uint32_t max_packet);
void xhci_poll(void);           // Eingetroffenes verteilen

// Übertragen: liefert die Zahl der Bytes, USB_ERROR oder USB_STALL. data
// darf keine Grenze von 64 KB überschreiten
int  xhci_control(struct usb_device *d, uint32_t type, uint32_t request,
                  uint32_t value, uint32_t index, void *data, uint32_t n);
int  xhci_bulk(struct usb_device *d, struct endpoint *e, void *data,
               uint32_t n, uint32_t timeout_ms);
