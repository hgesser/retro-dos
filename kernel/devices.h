// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// devices.h: information about devices and drives, for lspci, lsusb and df

#pragma once
#include <stdint.h>

#define DEVICE_NAME 96          // room for a name including the final 0

// Function 104h, texts are empty if they are not in pci.ids
struct pci_info {
    uint32_t bus, device, function;
    uint32_t vendor_id, device_id;
    uint32_t class_id;          // class and subclass, 8 bits each
    uint32_t revision;
    char     class_name[DEVICE_NAME];
    char     vendor[DEVICE_NAME];
    char     name[DEVICE_NAME];
};

// Function 105h, texts from usb.ids or from the device itself
struct usb_info {
    uint32_t bus;               // 1 = USB 2 and older, 2 = USB 3
    uint32_t number;            // number of the device, from 1
    uint32_t vendor_id, product_id;
    uint32_t class_id;          // 3 = input, 8 = mass storage, 9 = hub
    uint32_t speed;             // in kbit/s
    uint32_t hub;               // number of the hub in front, 0 = none
    uint32_t port;              // connected to this port of it, from 1
    uint32_t ports;             // for a hub: number of its ports
    char     vendor[DEVICE_NAME];
    char     product[DEVICE_NAME];
};

// Function 10Ah: network adapters. Number 0 is the one in use
#define NET_NO_PHY 0            // the chip at the cable does not answer
#define NET_DOWN   1            // no cable, or still agreeing on the speed
#define NET_UP     2
#define NET_TRYING 3            // only WLAN: is connecting
struct net_info {
    char     name[32];          // type of the controller
    uint8_t  mac[6];            // address of the adapter
    uint8_t  mac_known;         // 0 = we could not find it out
    uint8_t  full_duplex;       // can send and receive at the same time
    uint32_t state;             // NET_...
    uint32_t speed;             // in Mbit/s, 0 = not connected
    uint32_t phy_id;            // the chip at the cable: type and address
    uint32_t phy_address;       // NET_WLAN = there is none, this is the WLAN chip
    uint32_t sent, received;    // number of packets since boot
    uint32_t damaged;           // arrived with errors on the way
    uint32_t dropped;           // arrived, but there was no room for them
    // All 0 = not known yet
    uint8_t  ip[4], mask[4];    // our own address and which part is the network
    uint8_t  gateway[4];        // the way to all other networks
    uint8_t  dns[4];            // knows the addresses that belong to names
};
#define NET_WLAN  0xFFFFFFFF    // more about it: function 12Eh
#define NET_FRAME 1514          // largest packet: 14 bytes of header, 1500 data

// Function 10Bh: x0 = number from 0, x1 = pointer. The addresses we know so far,
// ERR_NOT_FOUND = no more. Function 10Ch: x0 = pointer. Ask for the mac of ip
struct arp_entry {
    uint8_t  ip[4];
    uint8_t  mac[6];
};

// Function 10Dh: x0 = pointer. Send a packet to ip and wait until it comes back
#define PING_MAX 8192           // largest size
struct ping {
    uint8_t  ip[4];
    uint32_t size;              // so many bytes of data
    uint32_t timeout;           // in milliseconds
    // Result
    uint32_t time;              // in microseconds
    uint32_t received;          // bytes of data
    uint32_t ttl;               // it could have gone through so many more routers
};

// UDP: single packets to and from programs on other devices. Function 10Eh opens a
// socket: x0 = our port, 0 = any that is free. Returns its number or an error,
// ERR_ACCESS = the port is taken. Function 111h: x0 = number, close it. At the end
// of a program this happens by itself.
// Function 10Fh: x0 = pointer. Send size bytes to port at ip. Function 110h: x0 =
// pointer. Wait for the next packet, ERR_NO_ANSWER = none in this time. Fills in
// the sender and size, before that size is the room at data. What does not fit is
// lost
#define UDP_MAX 8192            // largest size
struct udp_packet {
    int32_t  socket;
    uint8_t  ip[4];
    uint32_t port;
    uint32_t size;
    uint32_t timeout;           // in milliseconds, 0 = do not wait
    void    *data;
};

// TCP: connections, on which both sides send bytes in a row. Function 112h: x0 =
// pointer. Connect to port at ip, returns the number of the socket or an error.
// Function 115h: x0 = number, close it. What we have sent still arrives. At the end
// of a program this happens by itself
struct tcp_connect {
    uint8_t  ip[4];
    uint32_t port;
    uint32_t timeout;           // in milliseconds, 0 = do not wait, function 119h
                                // tells when there is a connection
    uint32_t our_port;          // 0 = any that is free
};
// Function 113h: x0 = pointer. Send size bytes. Function 114h: x0 = pointer. Wait
// for data. size is the room and then the number of bytes, at least 1. 0 = the other
// side has finished. ERR_NO_ANSWER = nothing has happened during the timeout
struct tcp_data {
    int32_t  socket;
    uint32_t size;
    uint32_t timeout;           // in milliseconds
    void    *data;
};
// Let others connect to us. Function 117h: x0 = our port, returns the number of a
// socket that waits for them or an error, ERR_ACCESS = the port is taken. Function
// 118h: x0 = pointer. Fetch the next connection, returns the number of its own
// socket. ERR_NO_ANSWER = none in this time
struct tcp_accept {
    int32_t  socket;            // from function 117h
    uint32_t timeout;           // in milliseconds, 0 = do not wait
};
// Function 119h: x0 = pointer. What is the matter with a connection? Does not wait
struct tcp_info {
    int32_t  socket;
    // Result
    uint8_t  ip[4];             // the other side
    uint32_t port;
    uint32_t connected;         // 0 = not yet
    uint32_t received;          // so many bytes are waiting for function 114h
    uint32_t room;              // so many bytes can be sent without waiting
    uint32_t finished;          // the other side sends nothing more
    int32_t  error;             // 0 = OK, otherwise the connection is gone
};
// Function 11Ah: x0 = number. We send nothing more, but still receive

// Keep copies of all packets that the adapter sends and receives, also while other
// programs run that this one has started. Function 11Bh: x0 = keep at most so many
// bytes of each packet, 0 = stop, then the copies can still be fetched. ERR_ACCESS =
// another program is doing this. It stops by itself at the end of the program.
// Function 11Ch: x0 = pointer. Fetch the next packet, ERR_NO_ANSWER = none in this
// time. What does not fit is lost
struct net_capture {
    uint32_t size;              // room at data, afterwards the bytes there
    uint32_t timeout;           // in milliseconds, 0 = do not wait
    void    *data;              // begins with the header of Ethernet
    // Result
    uint32_t length;            // size of the packet on the cable
    uint32_t lost;              // so many packets since the start had no room
    uint64_t time;              // when we saw it, in microseconds since some moment
    uint64_t now;               // the time at this moment, also with ERR_NO_ANSWER
};

// Function 11Fh: x0 = pointer, what has the mouse done? 1 = something, 0 = nothing
// more, ERR_NOT_FOUND = there is no mouse. x0 = 0: forget what happened so far.
// Movements with the same buttons are added up, so no click gets lost
#define MOUSE_LEFT   1
#define MOUSE_RIGHT  2
#define MOUSE_MIDDLE 4
struct mouse_event {
    int32_t  x, y;              // moved by so much to the right and down
    int32_t  wheel;             // so many notches, positive = away from the user
    uint32_t buttons;           // the ones that are pressed now
};

// Function 121h: x0 = number of a keyboard, from 0, x1 = pointer. ERR_NOT_FOUND = no
// more. KEYBOARD_NEW only tells the layout that newly connected ones get
#define KEYBOARD_NEW 0xFFFFFFFFu
struct keyboard_info {
    uint32_t vendor_id, product_id;
    uint32_t american;          // switched to the American layout with Ctrl-Alt-F1
    char     layout[4];         // "us", "uk", "gr" or "fr"
    char     vendor[DEVICE_NAME];       // may be empty
    char     product[DEVICE_NAME];
};
// Function 122h: x0 = name of a layout, x1 = for which keyboards: 0 = all, also later
// ones, 1 to FFFFh = only this one, counted from 1, also when it is connected again,
// otherwise all with this vendor (upper 16 bits) and product, also later. Errors:
// ERR_NAME = no such layout, ERR_NOT_FOUND = no such keyboard, ERR_FULL = too many
// different keyboards

// Function 106h: where is a drive?
#define PLACE_RAMDISK 0
#define PLACE_SD      1
#define PLACE_USB     2
struct drive_place {
    uint32_t type;              // PLACE_...
    uint32_t device;            // USB only: number of the device
    uint32_t slot;              // slot of a card reader, 0 = none
    uint32_t partition;         // 0 = medium without partitions
};

// The second core of the processor. A program there has no screen and no keyboard. What it
// prints becomes messages of the kernel, see log.h.
// Function 123h starts one and does not wait: x0 = name, x1 = parameters, x2 = environment,
// 0 = that of the caller. ERR_ACCESS = another one is still running, ERR_NOT_FOUND =
// no such file or no second core.
// Function 124h tells about it: x0 = number of the core, always 1 so far, x1 = pointer.
// Function 125h asks it to end, x0 = number of the core. That has the same effect as
// Ctrl-C, so it only ends when it calls a function of the BDOS
struct core_info {
    uint32_t running;           // 1 = a program is running or about to start
    uint32_t reserved;
    int64_t  code;              // exit code of the last one, or ERR_... if it did not start
    char     program[260];      // with its path, also of the last one
};

// Services: programs that start on the second core when somebody connects to their port.
// Such a program calls function 117h with this port as always. When it ends the kernel
// listens again. So it can serve one visitor or more, but it should end when nobody
// comes any more, because the programs of other services have to wait meanwhile.
// Function 126h adds one, x0 = pointer. Its program begins in the current directory and
// with the environment of the caller. program = 0: remove the service of this port, and
// end its program if it is running. Errors: ERR_EXISTS = the port has a service already,
// ERR_ACCESS = another program has the port, or the one to end does not react,
// ERR_NOT_FOUND = no such program or service, ERR_TOO_MANY = 8 are possible, ERR_DEVICE =
// the second core is not running
#define SERVICE_ARGS 512
struct service {
    uint32_t    port;
    uint32_t    reserved;
    const char *program;        // with its path
    const char *args;           // may be 0
};
// Function 127h: x0 = number from 0 in the order of the ports, x1 = pointer.
// ERR_NOT_FOUND = no more
#define SERVICE_WAITS 0
#define SERVICE_RUNS  1
#define SERVICE_ENDS  2         // shall end and be removed, but has not yet
struct service_info {
    uint32_t port;
    uint32_t state;             // SERVICE_...
    uint32_t connected;         // connections that the program serves
    uint32_t waiting;           // and those that wait for it
    uint8_t  ip[4];             // address of the first connection
    uint32_t other_port;
    uint32_t starts;            // of the program
    int32_t  error;             // ERR_... if it could not start the last time, or 0
    int64_t  code;              // exit code of the last time
    char     program[260];
    char     args[SERVICE_ARGS];
};
// Function 128h: for which port has this program been started? 0 = it is no service

// The session on core 0, for a program on the second core that shows it to somebody else.
// Function 129h tells what the screen shows: x0 = pointer
struct session_screen {
    uint16_t cells[30 * 80];    // as with function 102h
    uint32_t unicode[256];      // the most similar character for a terminal. Programs can
                                // change the images of characters
    uint32_t cursor;            // row * 256 + column
    uint32_t hidden;            // 1 = the cursor is off
    uint32_t graphics;          // 1 = a program draws, the text cannot be seen
    uint32_t reserved;
};
// Function 12Ah types characters as if they came from the keyboard: x0 = pointer, x1 =
// count. They are the same ones that a terminal on the serial port sends, but in CP437.
// ERR_TOO_MANY = not that many fit. With x1 = 0 it returns how many do. ERR_ACCESS = only
// the second core can do this

// Function 12Ch: what kind of computer is this? x0 = pointer. 0 = not known
struct system_info {
    uint64_t uptime;            // microseconds since power-on
    uint64_t memory;            // for programs, in bytes. The size of the whole memory is
    uint64_t memory_used;       // in the revision. So much of it is taken
    uint32_t revision;          // of the board, as raspberrypi.com describes it
    uint32_t processor;         // register MIDR_EL1
    uint32_t cores, cores_used; // on the chip, and those that Retro-DOS uses
    uint32_t clock, clock_max;  // in Hz: measured now, and the fastest one
    uint32_t temperature;       // in thousandths of a degree Celsius
    uint32_t width, height;     // of the screen in pixels
    uint32_t reserved;
};

// Function 12Dh: which WLANs are there? x0 = pointer to several of these, x1 = how many
// fit there. Returns how many there are, in no particular order. It only listens and
// sends nothing. That takes about 5 seconds. ERR_NETWORK = no WLAN chip, or without
// firmware, ERR_NO_ANSWER = the chip does not do it
#define WLAN_ENCRYPTED  0x01    // nothing else: WEP
#define WLAN_WPA        0x02
#define WLAN_WPA2       0x04
#define WLAN_WPA3       0x08
#define WLAN_ENTERPRISE 0x10    // with user names, not with a common password
#define WLAN_OWE        0x20    // encrypted, but without a password
struct wlan_network {
    uint8_t  name[32];          // any bytes, usually UTF-8
    uint8_t  name_length;       // 0 = it hides its name
    uint8_t  address[6];
    uint8_t  channel;           // up to 14 at 2.4 GHz, above that at 5 GHz
    int32_t  signal;            // in dBm, so always negative. -30 = very good
    uint32_t security;          // WLAN_..., 0 = open
};

// Function 12Eh: state of the WLAN chip, x0 = pointer. ERR_NETWORK = there is none, or
// without firmware
#define WLAN_OK          0
#define WLAN_NO_CONFIG   1      // no network in wpa_supplicant.conf
#define WLAN_NOT_FOUND   2      // none of these networks is there
#define WLAN_PASSWORD    3      // no agreement on the keys, usually a wrong password
#define WLAN_REFUSED     4      // another reason
#define WLAN_LOST        5      // was connected
struct wlan_state {
    uint8_t  name[32];          // of the network: connected, or the last one it has tried
    uint8_t  name_length;
    uint8_t  reserved[3];
    uint32_t state;             // NET_DOWN, NET_TRYING or NET_UP
    uint32_t error;             // WLAN_...
    int32_t  signal;            // in dBm, 0 = not connected
};

// Function 12Fh: end the connection, read wpa_supplicant.conf again and connect to the
// networks in there. Does not wait for that, see 12Eh. ERR_NETWORK as there
