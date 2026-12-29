// Retro-DOS
// drives.c: Datenträger untersuchen und ihre Partitionen zu Laufwerken machen
//
// A: ist die RAM-Disk, C: die SD-Karte. Ab D: folgt zuerst von jedem
// USB-Datenträger die erste Partition mit FAT32, danach kommen alle
// weiteren. So ändert eine zweite Partition nichts an den anderen Buchstaben

#include "bios.h"
#include "drives.h"
#include "file.h"
#include "partition.h"
#include "path.h"
#include "usb.h"

#define PARTITIONS 32           // so viele höchstens pro Datenträger
#define DRIVE_SD   2
#define DRIVE_USB  3
#define DEVICES    (DEV_USB + USB_DISKS)

// ---- Meldungen ----

static void print_size(const struct volume *v)
{
    uint32_t mb = (uint64_t)v->cluster_count * v->cluster_size / 2048;
    if (mb < 1024) {
        print_decimal(mb);
        print(" MB");
    } else {
        uint32_t tenths = (uint64_t)mb * 10 / 1024;
        print_decimal(tenths / 10);  print(",");
        print_decimal(tenths % 10);  print(" GB");
    }
}

static void print_medium(int dev)
{
    if (dev == DEV_RAMDISK) {
        print("RAM-Disk");
    } else if (dev == DEV_SD) {
        print("SD-Karte");
    } else {
        uint32_t device;
        int slot = usbdisk_where(dev - DEV_USB, &device);
        print("USB-Gerät ");
        print_decimal(device);
        if (slot > 0) {
            print(", Schacht ");
            print_decimal(slot);
        }
    }
}

static void print_partition(int dev, const struct partition *p)
{
    print_medium(dev);
    if (p->number > 0) {
        print(", Partition ");
        print_decimal(p->number);
    }
}

static void print_letter(int drive)
{
    const char letter[] = { 'A' + drive, 0 };
    print("Laufwerk ");  print(letter);  print(": ");
}

static void print_drive(int drive, int dev, const struct partition *p)
{
    const struct volume *v = get_drive(drive);
    char label[12];
    fat_label(v, label);
    print_letter(drive);
    print_partition(dev, p);
    print(", ");
    print_size(v);
    if (label[0]) {
        print(", ");
        print(label);
    }
    print("\r\n");
}

// Auf dem Datenträger war nichts für uns: warum?
static void explain(int dev, const struct partition *list, int count)
{
    if (count == PART_UNREADABLE) {
        print_medium(dev);
        print(": nicht lesbar\r\n");
        return;
    }
    if (count == PART_NONE) {
        static const struct partition whole;
        print_medium(dev);
        print(": keine Partitionen, Dateisystem ");
        print(partition_system(dev, &whole));
        print("\r\n");
        return;
    }
    for (int i = 0; i < count; i++) {
        print_partition(dev, &list[i]);
        print(": Dateisystem ");
        print(partition_system(dev, &list[i]));
        print("\r\n");
    }
}

// ---- Einbinden ----

static struct partition list[PARTITIONS];
static uint32_t partition_of[MAX_DRIVES];   // Nummer der Partition

// nächster freier Buchstabe ab first, -1 = alle vergeben
static int free_drive(int first)
{
    for (int d = first; d < MAX_DRIVES; d++)
        if (!get_drive(d)) return d;
    return -1;
}

// Partition einbinden, 0 = in Ordnung, -1 = kein FAT32
static int add(int first, int dev, const struct partition *p)
{
    int drive = free_drive(first);
    if (drive < 0) {
        struct volume v;
        if (fat_mount(&v, dev, p->start) != 0) return -1;
        print_partition(dev, p);
        print(": kein Laufwerksbuchstabe mehr frei\r\n");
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
    print("Laufwerk A: nicht gefunden.\r\n");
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

// Alles vergessen, was zu einem Gerät gehört
static void remove(int dev)
{
    for (int d = 1; d < MAX_DRIVES; d++) {
        struct volume *v = get_drive(d);
        if (!v || v->dev != dev) continue;
        file_forget(v);
        drive_unmount(d);
        print_letter(d);
        print("entfernt\r\n");
    }
}

void drives_update(void)
{
    static uint32_t known[DEVICES];     // Nummern der Medien vom letzten Mal
    uint32_t done[DEVICES];             // Beginn der ersten Partition + 1
    int changed = 0;

    for (int dev = DEV_SD; dev < DEVICES; dev++)
        if (known[dev] && bios.medium(dev) != known[dev]) remove(dev);

    for (int dev = DEV_SD; dev < DEVICES; dev++) {
        uint32_t medium = bios.medium(dev);
        done[dev] = 0;
        if (medium == known[dev]) medium = 0;       // nichts Neues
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
}
