// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// drives.c: examine media and turn their partitions into drives
//
// A: is the RAM disk, C: the SD card. From D: on, the first FAT32 partition of
// every USB medium comes first, then all the others. This way a second
// partition does not change the other letters

#include "bios.h"
#include "drives.h"
#include "file.h"
#include "log.h"
#include "partition.h"
#include "path.h"
#include "usb.h"

#define PARTITIONS 32           // at most this many per medium
#define DRIVE_SD   2
#define DRIVE_USB  3
#define DEVICES    (DEV_USB + USB_DISKS)

// ---- Messages ----

// At boot the screen stays empty. After that people want to see which letter a stick
// has got
static int news = LOG_NOTICE;

static void print_size(const struct volume *v)
{
    uint32_t mb = (uint64_t)v->cluster_count * v->cluster_size / 2048;
    if (mb < 1024) {
        print_decimal(mb);
        print(" MB");
    } else {
        uint32_t tenths = (uint64_t)mb * 10 / 1024;
        print_decimal(tenths / 10);  print(".");
        print_decimal(tenths % 10);  print(" GB");
    }
}

static void print_medium(int dev)
{
    if (dev == DEV_RAMDISK) {
        print("RAM disk");
    } else if (dev == DEV_SD) {
        print("SD card");
    } else {
        uint32_t device;
        int slot = usbdisk_where(dev - DEV_USB, &device);
        print("USB device ");
        print_decimal(device);
        if (slot > 0) {
            print(", slot ");
            print_decimal(slot);
        }
    }
}

static void print_partition(int dev, const struct partition *p)
{
    print_medium(dev);
    if (p->number > 0) {
        print(", partition ");
        print_decimal(p->number);
    }
}

static void print_letter(int drive)
{
    const char letter[] = { 'A' + drive, 0 };
    print(letter);  print(": ");
}

static void print_drive(int drive, int dev, const struct partition *p)
{
    const struct volume *v = get_drive(drive);
    char label[12];
    fat_label(v, label);
    log_start(news, "drives");
    print_letter(drive);
    print_partition(dev, p);
    print(", ");
    print_size(v);
    if (label[0]) {
        print(", ");
        print(label);
    }
    log_end();
}

// There was nothing for us on the medium: why?
static void explain(int dev, const struct partition *list, int count)
{
    if (count == PART_UNREADABLE) {
        log_start(LOG_WARN, "drives");
        print_medium(dev);
        print(": cannot be read");
        log_end();
        return;
    }
    if (count == PART_NONE) {
        static const struct partition whole;
        log_start(news, "drives");
        print_medium(dev);
        print(": no partitions, file system ");
        print(partition_system(dev, &whole));
        log_end();
        return;
    }
    for (int i = 0; i < count; i++) {
        log_start(news, "drives");
        print_partition(dev, &list[i]);
        print(": file system ");
        print(partition_system(dev, &list[i]));
        log_end();
    }
}

// ---- Mounting ----

static struct partition list[PARTITIONS];
static uint32_t partition_of[MAX_DRIVES];   // number of the partition

// next free letter from first on, -1 = all taken
static int free_drive(int first)
{
    for (int d = first; d < MAX_DRIVES; d++)
        if (!get_drive(d)) return d;
    return -1;
}

// Mount a partition, 0 = OK, -1 = not FAT32
static int add(int first, int dev, const struct partition *p)
{
    int drive = free_drive(first);
    if (drive < 0) {
        struct volume v;
        if (fat_mount(&v, dev, p->start) != 0) return -1;
        log_start(LOG_WARN, "drives");
        print_partition(dev, p);
        print(": no drive letter left");
        log_end();
        return 0;
    }
    if (drive_mount(drive, dev, p->start) != 0) return -1;
    partition_of[drive] = p->number;
    print_drive(drive, dev, p);
    return 0;
}

void ramdisk_init(void)
{
    int count = partitions_find(DEV_RAMDISK, list, PARTITIONS);
    for (int i = 0; i < count; i++)
        if (drive_mount(0, DEV_RAMDISK, list[i].start) == 0) {
            partition_of[0] = list[i].number;
            return;
        }
    log_text(LOG_CRIT, "drives", "A: not found");
}

int drive_place(int drive, struct drive_place *place)
{
    const struct volume *v = get_drive(drive);
    if (!v) return -1;
    *place = (struct drive_place){ .partition = partition_of[drive] };
    if (v->dev == DEV_RAMDISK) {
        place->type = PLACE_RAMDISK;
    } else if (v->dev == DEV_SD) {
        place->type = PLACE_SD;
    } else {
        place->type = PLACE_USB;
        int slot = usbdisk_where(v->dev - DEV_USB, &place->device);
        place->slot = slot > 0 ? slot : 0;
    }
    return 0;
}

// Forget everything that belongs to a device
static void remove(int dev)
{
    for (int d = 1; d < MAX_DRIVES; d++) {
        struct volume *v = get_drive(d);
        if (!v || v->dev != dev) continue;
        file_forget(v);
        drive_unmount(d);
        log_start(news, "drives");
        print_letter(d);
        print("removed");
        log_end();
    }
}

void drives_update(void)
{
    static uint32_t known[DEVICES];     // numbers of the media from last time
    uint32_t done[DEVICES];             // start of the first partition + 1
    int changed = 0;

    for (int dev = DEV_SD; dev < DEVICES; dev++)
        if (known[dev] && bios.medium(dev) != known[dev]) remove(dev);

    for (int dev = DEV_SD; dev < DEVICES; dev++) {
        uint32_t medium = bios.medium(dev);
        done[dev] = 0;
        if (medium == known[dev]) medium = 0;       // nothing new
        else                      known[dev] = medium;
        if (!medium) continue;

        changed = 1;
        int count = partitions_find(dev, list, PARTITIONS), other = 0;
        for (int i = 0; i < count && !done[dev]; i++) {
            if (list[i].efi) {
                struct volume v;
                other |= fat_mount(&v, dev, list[i].start) == 0;
            } else if (add(dev == DEV_SD ? DRIVE_SD : DRIVE_USB, dev,
                           &list[i]) == 0) {
                done[dev] = list[i].start + 1;
            }
        }
        if (!done[dev] && !other) explain(dev, list, count);
        if (!done[dev] && other) done[dev] = 0xFFFFFFFF;
    }
    for (int dev = DEV_SD; changed && dev < DEVICES; dev++) {
        if (!done[dev]) continue;
        int count = partitions_find(dev, list, PARTITIONS);
        for (int i = 0; i < count; i++)
            if (list[i].start + 1 != done[dev]) add(DRIVE_USB, dev, &list[i]);
    }
    news = LOG_VERBOSE;
}
