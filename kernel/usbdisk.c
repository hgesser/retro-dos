// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// usbdisk.c: USB sticks and card readers. They understand SCSI commands, each
// in three steps: a wrapper with the command (31 bytes), data, status (13
// bytes)

#include "bios.h"
#include "log.h"
#include "mmu.h"
#include "timer.h"
#include "usb.h"

#define BLOCK   512
#define AT_ONCE 64                  // blocks in one command

struct disk {
    struct usb_device *device;
    uint32_t interface;
    uint32_t unit;                  // slot of a card reader, from 0
    int      units;                 // the device has this many
    uint32_t blocks;                // number of blocks
    int      gone;                  // does not answer any more
    uint32_t medium;                // number of the medium, 0 = none
    int      unusable;              // inserted, but unusable
};

static struct disk disks[USB_DISKS];    // device = 0: free
static uint32_t    last_medium = 0;
static uint32_t    tag = 0;         // number of the command

// Memory for the controller. A transfer must not cross a multiple of 64 KB, so data
// starts at a multiple of its size
static LARGE_FOR_DEVICES(AT_ONCE * BLOCK) uint8_t data[AT_ONCE * BLOCK];
static FOR_DEVICES(64)   uint8_t envelope[31];
static FOR_DEVICES(64)   uint8_t receipt[13];

#define TEST_READY    0x00
#define REQUEST_SENSE 0x03
#define INQUIRY       0x12
#define READ_CAPACITY 0x25
#define READ_BLOCKS   0x28
#define WRITE_BLOCKS  0x2A

// How serious an error is
#define FAILED   -1                 // command failed, stick answers
#define CONFUSED -2                 // sequence disturbed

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

// Restart the sequence. A device that does not answer this at all is gone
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

// Execute a command with n bytes in data, 0 = OK. argument is the block number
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
    envelope[14] = 10;                              // length of the command
    uint8_t *c = &envelope[15];
    c[0] = operation;
    if (operation == REQUEST_SENSE || operation == INQUIRY) {
        envelope[14] = 6;
        c[4] = n;
    } else if (operation == TEST_READY) {
        envelope[14] = 6;
    } else if (operation != READ_CAPACITY) {
        for (int i = 0; i < 4; i++) c[2 + i] = argument >> (24 - 8 * i);
        c[7] = n / BLOCK >> 8;
        c[8] = n / BLOCK;
    }

    if (xhci_bulk(d, &d->out, envelope, 31, 5000) != 31) return CONFUSED;

    int moved = 0;
    if (n > 0) {
        struct endpoint *e = in ? &d->in : &d->out;
        moved = xhci_bulk(d, e, data, n, 10000);
        if (moved == USB_ERROR) return CONFUSED;
        if (moved == USB_STALL) {                   // the status comes anyway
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
    // These two answers may be shorter than asked for
    if (operation == REQUEST_SENSE || operation == INQUIRY) return 0;
    return moved == (int)n ? 0 : FAILED;
}

#define NO_MEDIUM -3                // slot is empty
#define CHANGED   -4                // there is a different one in it

// After FAILED ask what was wrong. Some sticks accept nothing new before that
static int reason(struct disk *k)
{
    if (scsi(k, REQUEST_SENSE, 0, 1, 18) != 0) return FAILED;
    switch (data[12]) {
        case 0x3A:                  // no medium
        case 0x25: return NO_MEDIUM;    // this slot does not exist at all
        case 0x28: return CHANGED;
    }
    return FAILED;
}

// with retries
static int run(struct disk *k, uint32_t operation, uint32_t argument,
               int in, uint32_t n)
{
    for (int i = 0; i < 3; i++) {
        // Do not wait for an answer if nothing is plugged in any more
        if (!xhci_connected(k->device->root_port)) lose(k);
        if (k->gone) return -1;
        int r = scsi(k, operation, argument, in, n);
        if (r == 0) return 0;
        if (r == CONFUSED) {
            recover(k);
        } else {
            r = reason(k);
            if (r == NO_MEDIUM || r == CHANGED) {
                // What was known about the old medium is no longer valid
                k->medium = 0;
                return -1;
            }
        }
        // When writing, the blocks are still in data, but REQUEST_SENSE has
        // overwritten it. So the caller does the retry
        if (n > 0 && !in) return -1;
    }
    return -1;
}

// After power-on a stick is often not ready yet. An empty slot never will be
static int wait_ready(struct disk *k)
{
    uint64_t start = micros();
    int empty = 0;
    for (;;) {
        int r = scsi(k, TEST_READY, 0, 0, 0);
        if (r == 0) return 0;
        if (r == CONFUSED) recover(k);
        else if (reason(k) == NO_MEDIUM && ++empty == 3)
            return NO_MEDIUM;                       // three times, to be safe
        if (k->gone || micros() - start > 3000000) return FAILED;
        wait(100000);
    }
}

static void message(int level, const struct disk *k, const char *s)
{
    log_start(level, "usb");
    print("device ");      print_decimal(usb_number(k->device));
    if (k->units > 1) {
        print(", slot ");  print_decimal(k->unit + 1);
    }
    print(s);
    log_end();
}

// Mass storage does not have to be a disk. Some network adapters pretend to be a CD
// drive with drivers for Windows, and hard disks may have a unit for their case.
// Without a clear answer assume a disk
static int is_disk(struct disk *k)
{
    data[0] = 0;
    int r = scsi(k, INQUIRY, 0, 1, 36);
    if (r == CONFUSED) recover(k);
    if (r == FAILED) reason(k);
    if (r != 0) return 1;

    uint32_t type = data[0] & 0x1F;
    if (type == 0 || type == 7 || type == 14 || type == 31)
        return 1;                       // disk, optical disk, simple disk, unknown
    message(LOG_NOTICE, k, type == 5 ? ": reports as a CD drive, not used"
                                     : ": does not report as a disk, not used");
    return 0;
}

// Read the size of a new medium
static void start_medium(struct disk *k)
{
    if (run(k, READ_CAPACITY, 0, 1, 8) != 0) return;    // again next time
    if (get32be(&data[4]) != BLOCK) {
        message(LOG_WARN, k, ": no blocks of 512 bytes");
        k->unusable = 1;
        return;
    }
    k->blocks = get32be(&data[0]);                  // number of the last one
    if (k->blocks != 0xFFFFFFFF) k->blocks++;
    k->medium = ++last_medium;
}

void usbdisk_add(struct usb_device *d, uint32_t interface)
{
    // Highest number of a slot. Many sticks refuse to answer
    int units = 1;
    if (xhci_control(d, 0xA1, 0xFE, 0, interface, data, 1) == 1
        && data[0] < 16)
        units = data[0] + 1;

    for (int i = 0; i < units; i++) {
        struct disk *k = disks;
        while (k < disks + USB_DISKS && k->device) k++;
        if (k == disks + USB_DISKS) {
            log_text(LOG_WARN, "usb", "too many media");
            return;
        }
        *k = (struct disk){ .device = d, .interface = interface,
                            .unit = i, .units = units };
        if (!is_disk(k)) {              // leave it alone, also in usbdisk_poll()
            *k = (struct disk){ 0 };
            continue;
        }
        int r = wait_ready(k);
        if (r == 0) {
            start_medium(k);
            continue;
        }
        if (r == NO_MEDIUM) message(LOG_NOTICE, k, ": no medium inserted");
        else                message(LOG_WARN, k, ": storage is not ready");
        if (k->gone) return;
    }
}

void usbdisk_remove(struct usb_device *d)
{
    for (int i = 0; i < USB_DISKS; i++)
        if (disks[i].device == d) disks[i] = (struct disk){ 0 };
}

// Card readers do not report when someone changes the card. So ask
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
    *device = k->device ? usb_number(k->device) : 0;
    return k->units > 1 ? k->unit + 1 : 0;
}

// data is not in the cache, so every access to it takes long. That is why it is always
// 8 bytes, no matter where buf begins
static void from_data(uint8_t *buf, uint32_t n)
{
    const volatile uint64_t *d = (const volatile uint64_t *)data;
    for (; n > 0; n -= 8, buf += 8) {
        uint64_t v = *d++;
        __builtin_memcpy(buf, &v, 8);
    }
}

static void to_data(const uint8_t *buf, uint32_t n)
{
    volatile uint64_t *d = (volatile uint64_t *)data;
    for (; n > 0; n -= 8, buf += 8) {
        uint64_t v;
        __builtin_memcpy(&v, buf, 8);
        *d++ = v;
    }
}

static int is_there(int disk, uint32_t block, uint32_t count)
{
    return usbdisk_medium(disk) && block < disks[disk].blocks
           && count <= disks[disk].blocks - block;
}

// count blocks, as many as fit into data
static int read_some(int disk, uint32_t block, uint32_t count, uint8_t *buf)
{
    if (run(&disks[disk], READ_BLOCKS, block, 1, count * BLOCK) != 0) return -1;
    from_data(buf, count * BLOCK);
    return 0;
}

static int write_some(int disk, uint32_t block, uint32_t count, const uint8_t *buf)
{
    for (int i = 0; i < 3; i++) {
        to_data(buf, count * BLOCK);
        if (run(&disks[disk], WRITE_BLOCKS, block, 0, count * BLOCK) == 0) return 0;
        if (!usbdisk_medium(disk)) break;           // changed
    }
    return -1;
}

int usbdisk_read(int disk, uint32_t block, uint32_t count, void *buf)
{
    uint8_t *p = buf;
    if (!is_there(disk, block, count)) return -1;
    for (uint32_t n; count > 0; block += n, count -= n, p += n * BLOCK) {
        n = count < AT_ONCE ? count : AT_ONCE;
        if (read_some(disk, block, n, p) == 0) continue;
        // Maybe it does not like so many. One by one we also get what is still good
        for (uint32_t i = 0; i < n; i++)
            if (!usbdisk_medium(disk)
                || read_some(disk, block + i, 1, p + i * BLOCK) != 0) return -1;
    }
    return 0;
}

int usbdisk_write(int disk, uint32_t block, uint32_t count, const void *buf)
{
    const uint8_t *p = buf;
    if (!is_there(disk, block, count)) return -1;
    for (uint32_t n; count > 0; block += n, count -= n, p += n * BLOCK) {
        n = count < AT_ONCE ? count : AT_ONCE;
        if (write_some(disk, block, n, p) == 0) continue;
        for (uint32_t i = 0; i < n; i++)
            if (!usbdisk_medium(disk)
                || write_some(disk, block + i, 1, p + i * BLOCK) != 0) return -1;
    }
    return 0;
}
