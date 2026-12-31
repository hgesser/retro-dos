// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// pci.c: list devices on the PCI bus, in the form of "lspci -nn"

#include "bios.h"
#include "ids.h"
#include "log.h"
#include "pcie.h"

// Configuration, the same for all devices
#define PCI_ID     0x00         // vendor, device above it
#define PCI_CLASS  0x08         // revision, above it 24 bits of class
#define PCI_HEADER 0x0C
#define MANY_FUNCTIONS (1u << 23)

// Read the description of a function and look up its names
static void describe(pci_reader *read, uint32_t bus, uint32_t device,
                     uint32_t function, struct pci_info *p)
{
    uint32_t id = read(bus, device, function, PCI_ID);
    uint32_t c  = read(bus, device, function, PCI_CLASS);
    p->bus       = bus;
    p->device    = device;
    p->function  = function;
    p->vendor_id = id & 0xFFFF;
    p->device_id = id >> 16;
    p->class_id  = c >> 16;
    p->revision  = c & 0xFF;
    ids_device(IDS_PCI, p->vendor_id, p->device_id, p->vendor, p->name);
    ids_class(IDS_PCI, p->class_id >> 8, p->class_id & 0xFF, p->class_name);
}

int pci_device(pci_reader *read, uint32_t n, struct pci_info *info)
{
    for (uint32_t bus = 0; bus < PCIE_BUSES; bus++)
        for (uint32_t device = 0; device < 32; device++) {
            uint32_t functions = 1;
            for (uint32_t f = 0; f < functions; f++) {
                uint32_t id = read(bus, device, f, PCI_ID);
                if ((id & 0xFFFF) == 0xFFFF || id == 0) continue;
                if (f == 0 && read(bus, device, 0, PCI_HEADER) & MANY_FUNCTIONS)
                    functions = 8;
                if (n-- > 0) continue;
                describe(read, bus, device, f, info);
                return 0;
            }
        }
    return -1;
}

void pci_list(pci_reader *read)
{
    static struct pci_info p;
    for (uint32_t n = 0; pci_device(read, n, &p) == 0; n++) {
        log_start(LOG_NOTICE, "pci");
        print_digits(p.bus, 2);       print(":");
        print_digits(p.device, 2);    print(".");
        print_digits(p.function, 1);
        print(" ");    print(p.class_name[0] ? p.class_name : "Class");
        print(" [");   print_digits(p.class_id, 4);
        print("]: ");
        print(p.vendor[0] ? p.vendor : "Unknown vendor");
        print(" ");    print(p.name[0] ? p.name : "Unknown device");
        print(" [");   print_digits(p.vendor_id, 4);
        print(":");    print_digits(p.device_id, 4);
        print("]");
        if (p.revision) {
            print(" (rev ");  print_digits(p.revision, 2);  print(")");
        }
        log_end();
    }
}
