// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// usb.c: find and set up USB devices

#include "bios.h"
#include "cp437.h"
#include "ids.h"
#include "log.h"
#include "usbkbd.h"
#include "mmu.h"
#include "timer.h"
#include "usb.h"

#define MAX_DEVICES 32

static struct usb_device devices[MAX_DEVICES];
static int running = 0;         // the controller is running

// The controller writes the answers here
static FOR_DEVICES(4096) uint8_t buf[1024];

// Requests every device understands
#define GET_STATUS        0
#define CLEAR_FEATURE     1
#define SET_FEATURE       3
#define GET_DESCRIPTOR    6
#define SET_CONFIGURATION 9
#define SET_HUB_DEPTH     12

// Descriptors
#define DEVICE        1
#define CONFIGURATION 2
#define STRING        3
#define INTERFACE     4
#define ENDPOINT      5
#define INPUT         0x21      // for keyboards, mice and the like
#define INPUT_REPORT  0x22
#define COMPANION     48        // addition to the endpoint for USB 3
#define HUB           0x29
#define SUPER_HUB     0x2A

#define CLASS_INPUT   3
#define CLASS_STORAGE 8
#define CLASS_HUB     9

static uint32_t get16(const uint8_t *p)
{
    return p[0] | p[1] << 8;
}

static int get_descriptor(struct usb_device *d, uint32_t type, uint32_t kind,
                          uint32_t n)
{
    int r = xhci_control(d, 0x80 | type, GET_DESCRIPTOR, kind << 8, 0, buf, n);
    return r == (int)n ? 0 : -1;
}

int usb_clear_halt(struct usb_device *d, struct endpoint *e)
{
    return xhci_control(d, 0x02, CLEAR_FEATURE, 0, e->address, 0, 0);
}

static void attach(struct usb_device *hub, uint32_t port, uint32_t speed);

// ---- Hubs ----

#define PORT_RESET     4        // properties of a port
#define PORT_POWER     8
#define C_CONNECTION   16
#define C_RESET        20

static int port_feature(struct usb_device *d, uint32_t request,
                        uint32_t feature, uint32_t port)
{
    return xhci_control(d, 0x23, request, feature, port, 0, 0);
}

// State in the lower, changes in the upper 16 bits, 0 = error
static uint32_t port_status(struct usb_device *d, uint32_t port)
{
    if (xhci_control(d, 0xA3, GET_STATUS, 0, port, buf, 4) != 4) return 0;
    return get16(buf) | get16(buf + 2) << 16;
}

// Reset the port of a hub, returns the speed
static uint32_t reset_hub_port(struct usb_device *d, uint32_t port)
{
    if (port_feature(d, SET_FEATURE, PORT_RESET, port) != 0) return 0;
    uint64_t start = micros();
    uint32_t s;
    do {
        wait(10000);
        s = port_status(d, port);
        if (micros() - start > 800000) return 0;
    } while (!(s & 1u << 20) || s & 1u << 4);
    port_feature(d, CLEAR_FEATURE, C_RESET, port);
    port_feature(d, CLEAR_FEATURE, C_CONNECTION, port);
    wait(20000);
    if (!(s & 1u << 1)) return 0;               // not enabled
    if (d->speed >= USB_SUPER) return d->speed;
    return s & 1u << 9 ? USB_LOW : s & 1u << 10 ? USB_HIGH : USB_FULL;
}

static void setup_hub(struct usb_device *d)
{
    int super = d->speed >= USB_SUPER;
    if (get_descriptor(d, 0x20, super ? SUPER_HUB : HUB, 7) != 0) return;
    uint32_t count = buf[2], think_time = get16(buf + 3) >> 5 & 3;
    uint32_t power_ms = buf[5] * 2;
    if (xhci_set_hub(d, count, think_time) != 0) return;
    d->ports = count;
    if (super) xhci_control(d, 0x20, SET_HUB_DEPTH, d->depth, 0, 0, 0);

    for (uint32_t p = 1; p <= count; p++)
        port_feature(d, SET_FEATURE, PORT_POWER, p);
    wait((power_ms + 200) * 1000);              // power, devices report

    for (uint32_t p = 1; p <= count; p++) {
        if (!(port_status(d, p) & 1)) continue; // nothing plugged in
        uint32_t speed = reset_hub_port(d, p);
        if (speed) attach(d, p, speed);
    }
}

// ---- Listing devices ----

// Read a text the device itself provides, number 0 = none
static void read_string(struct usb_device *d, uint32_t index, char *s)
{
    int n = 0, used = 0;
    if (index != 0) {
        int r = xhci_control(d, 0x80, GET_DESCRIPTOR, STRING << 8 | index,
                             0x0409, buf, 255);     // in English
        if (r > 2 && buf[1] == STRING) {
            if (r > buf[0]) r = buf[0];
            for (int i = 2; i + 1 < r && n < IDS_NAME - 1; i += 2) {
                uint32_t u = get16(&buf[i]);
                if (u < ' ') continue;
                uint8_t c = cp437_from_unicode(u);
                s[n++] = c ? c : '?';
                if (u != ' ') used = n;             // no spaces at the end
            }
        }
    }
    s[used] = 0;
}

// Linux treats USB 2 and USB 3 as two buses, for every controller
static uint32_t bus_number(const struct usb_device *d)
{
    return d->controller * 2 + (d->speed >= USB_SUPER ? 2 : 1);
}

// Every controller counts its slots from 1. So use the place in our own list,
// then no two devices have the same number
uint32_t usb_number(const struct usb_device *d)
{
    return d - devices + 1;
}

// A line like that of lsusb. What is
// not in usb.ids the device should name itself
static void list(struct usb_device *d, uint32_t vendor_text,
                 uint32_t product_text)
{
    ids_device(IDS_USB, d->id >> 16, d->id & 0xFFFF, d->vendor, d->product);
    if (!d->vendor[0])  read_string(d, vendor_text, d->vendor);
    if (!d->product[0]) read_string(d, product_text, d->product);

    log_start(LOG_NOTICE, "usb");
    print("Bus 00");
    print_decimal(bus_number(d));
    print(" Device ");
    uint32_t number = usb_number(d);
    print_decimal(number / 100);
    print_decimal(number / 10 % 10);
    print_decimal(number % 10);
    print(": ID ");  print_digits(d->id >> 16, 4);
    print(":");      print_digits(d->id & 0xFFFF, 4);
    print(" ");      print(d->vendor[0] ? d->vendor : "Unknown vendor");
    print(" ");      print(d->product[0] ? d->product : "Unknown device");
    log_end();
}

int usb_device_info(uint32_t n, struct usb_info *info)
{
    // in kbit/s, the controller defines the order
    static const uint32_t speeds[] = {
        0, 12000, 1500, 480000, 5000000, 10000000
    };
    for (struct usb_device *d = devices; d < devices + MAX_DEVICES; d++) {
        if (!d->slot || n-- > 0) continue;
        *info = (struct usb_info){
            .bus        = bus_number(d),
            .number     = usb_number(d),
            .vendor_id  = d->id >> 16,
            .product_id = d->id & 0xFFFF,
            .class_id   = d->class,
            .speed      = d->speed <= 5 ? speeds[d->speed] : 0,
            .hub        = d->hub ? usb_number(d->hub) : 0,
            .port       = d->port,
            .ports      = d->ports,
        };
        for (int i = 0; i < DEVICE_NAME; i++) {
            info->vendor[i]  = d->vendor[i];
            info->product[i] = d->product[i];
        }
        return 0;
    }
    return -1;
}

// ---- Setting up devices ----

// buf holds the configuration. Find the first mass storage interface and set up
// its endpoints
static void setup_storage(struct usb_device *d, uint32_t length)
{
    struct { uint32_t address, size, burst; } found[2] = { 0 }, *last = 0;
    uint32_t interface = 0;
    int inside = 0;

    for (uint32_t i = 0; i + 2 <= length && buf[i] >= 2; i += buf[i]) {
        const uint8_t *p = &buf[i];
        if (i + p[0] > length) break;
        if (p[1] == INTERFACE && p[0] >= 9) {
            if (found[0].address && found[1].address) break;
            // SCSI commands in simple packaging ("Bulk Only")
            inside = p[3] == 0 && p[5] == CLASS_STORAGE && p[6] == 6
                     && p[7] == 0x50;
            if (inside) interface = p[2];
            last = 0;
        } else if (p[1] == ENDPOINT && p[0] >= 7) {
            last = 0;
            if (!inside || (p[3] & 3) != 2) continue;   // only bulk
            last = &found[p[2] >> 7];
            last->address = p[2];
            last->size    = get16(p + 4) & 0x7FF;
        } else if (p[1] == COMPANION && p[0] >= 6 && last) {
            last->burst = p[2];
        }
    }
    if (!found[0].address || !found[1].address) return;

    uint32_t configuration = buf[5];
    if (xhci_add_bulk(d, &d->out, found[0].address, found[0].size,
                      found[0].burst) != 0
        || xhci_add_bulk(d, &d->in, found[1].address, found[1].size,
                         found[1].burst) != 0
        || xhci_control(d, 0x00, SET_CONFIGURATION, configuration,
                        0, 0, 0) != 0)
        return;
    usbdisk_add(d, interface);
}

// The same for the first keyboard and the first mouse, both only if they can also
// send simple reports. The receiver of a wireless set is one device with two interfaces
static void setup_input(struct usb_device *d, uint32_t length)
{
    struct input {
        uint32_t interface, address, size, interval, description;
    } keyboard = { 0 }, mouse = { 0 }, *now = 0;
    uint32_t configuration = buf[5];

    for (uint32_t i = 0; i + 2 <= length && buf[i] >= 2; i += buf[i]) {
        const uint8_t *p = &buf[i];
        if (i + p[0] > length) break;
        if (p[1] == INTERFACE && p[0] >= 9) {
            now = 0;
            if (p[3] != 0 || p[5] != CLASS_INPUT || p[6] != 1) continue;
            if (p[7] == 1 && !keyboard.address) now = &keyboard;
            if (p[7] == 2 && !mouse.address)    now = &mouse;
            if (now) now->interface = p[2];
        } else if (now && p[1] == INPUT && p[0] >= 9 && p[6] == INPUT_REPORT) {
            now->description = get16(p + 7);
        } else if (now && p[1] == ENDPOINT && p[0] >= 7 && !now->address
                   && p[2] >> 7 && (p[3] & 3) == 3) {
            now->address  = p[2];
            now->size     = get16(p + 4) & 0x7FF;
            now->interval = p[6];
        }
    }
    if (keyboard.address && xhci_add_interrupt(d, &d->in, keyboard.address,
                                               keyboard.size, keyboard.interval) != 0)
        keyboard.address = 0;
    if (mouse.address && xhci_add_interrupt(d, &d->mouse, mouse.address, mouse.size,
                                            mouse.interval) != 0)
        mouse.address = 0;
    if (!keyboard.address && !mouse.address) return;
    if (xhci_control(d, 0x00, SET_CONFIGURATION, configuration, 0, 0, 0) != 0) return;
    if (keyboard.address) keyboard_add(d, keyboard.interface, keyboard.size);
    if (mouse.address)
        mouse_add(d, mouse.interface, mouse.size, buf,
                  mouse.description < sizeof buf ? mouse.description : sizeof buf);
}

// Read the descriptors and set up the device, 0 = OK
static int setup_device(struct usb_device *d)
{
    // Byte 7 tells how large control packets may be. Only with USB_FULL this is
    // not clear beforehand
    if (get_descriptor(d, 0, DEVICE, 8) != 0) return -1;
    if (d->speed == USB_FULL && buf[7] != 8
        && xhci_set_control_size(d, buf[7]) != 0)
        return -1;
    if (get_descriptor(d, 0, DEVICE, 18) != 0) return -1;
    d->id = get16(buf + 8) << 16 | get16(buf + 10);
    d->class = buf[4];
    list(d, buf[14], buf[15]);

    if (get_descriptor(d, 0, CONFIGURATION, 9) != 0) return -1;
    uint32_t length = get16(buf + 2);
    if (length > sizeof buf) length = sizeof buf;
    if (get_descriptor(d, 0, CONFIGURATION, length) != 0) return -1;

    // Most devices only tell their class in the interface
    for (uint32_t i = 0; !d->class && i + 6 <= length && buf[i] >= 2;
         i += buf[i])
        if (buf[i + 1] == INTERFACE) d->class = buf[i + 5];

    if (d->class == CLASS_HUB) {
        if (xhci_control(d, 0x00, SET_CONFIGURATION, buf[5], 0, 0, 0) != 0)
            return -1;
        setup_hub(d);
    } else {
        setup_storage(d, length);
        if (!d->in.index) setup_input(d, length);
    }
    return 0;
}

// Remove a device, a hub with everything connected to it
static void detach(struct usb_device *d)
{
    for (int i = 0; i < MAX_DEVICES; i++)
        if (devices[i].slot && devices[i].hub == d) detach(&devices[i]);
    usbdisk_remove(d);
    keyboard_remove(d);
    mouse_remove(d);
    xhci_remove_device(d);
}

static void detach_port(struct usb_device *hub, uint32_t port)
{
    for (int i = 0; i < MAX_DEVICES; i++)
        if (devices[i].slot && devices[i].hub == hub
            && devices[i].port == port)
            detach(&devices[i]);
}

// New device on a port of the controller (hub = 0) or of a hub
static void attach(struct usb_device *hub, uint32_t port, uint32_t speed)
{
    struct usb_device *d = devices;
    while (d < devices + MAX_DEVICES && d->slot) d++;
    if (d == devices + MAX_DEVICES) {
        log_text(LOG_WARN, "usb", "too many devices");
        return;
    }

    *d = (struct usb_device){ .speed = speed, .root_port = port,
                              .hub = hub, .port = port };
    if (hub) {
        if (hub->depth >= 5) return;            // USB does not allow more
        d->root_port = hub->root_port;
        d->depth = hub->depth + 1;
        d->route = hub->route
                   | (port < 15 ? port : 15) << 4 * hub->depth;
        if (speed == USB_FULL || speed == USB_LOW) {
            d->tt_slot = hub->speed == USB_HIGH ? hub->slot : hub->tt_slot;
            d->tt_port = hub->speed == USB_HIGH ? port      : hub->tt_port;
        }
    }
    if (xhci_add_device(d) != 0 || setup_device(d) != 0) {
        log_start(LOG_WARN, "usb");
        print("device on port ");  print_decimal(port);
        print(" does not answer");
        log_end();
        detach(d);
    }
}

void usb_scan(void)
{
    // After power-on devices need time before they report
    running = 1;
    wait(500000);
    for (int port = 1; port <= xhci_ports(); port++) {
        if (!xhci_connected(port)) continue;
        uint32_t speed = xhci_reset_port(port);
        if (speed) attach(0, port, speed);
    }
}

// Until a plug sits properly, the contact is shaky
#define SETTLE 100000

void usb_poll(void)
{
    if (!running) return;
    for (int port = 1; port <= xhci_ports(); port++) {
        if (!xhci_port_changed(port)) continue;
        detach_port(0, port);
        wait(SETTLE);
        uint32_t speed = xhci_reset_port(port);
        if (speed) attach(0, port, speed);
    }
    for (struct usb_device *d = devices; d < devices + MAX_DEVICES; d++)
        for (uint32_t p = 1; d->slot && p <= d->ports; p++) {
            if (!(port_status(d, p) & 1u << 16)) continue;
            port_feature(d, CLEAR_FEATURE, C_CONNECTION, p);
            detach_port(d, p);
            wait(SETTLE);
            if (!(port_status(d, p) & 1)) continue;
            uint32_t speed = reset_hub_port(d, p);
            if (speed) attach(d, p, speed);
        }
    usbdisk_poll();
}
