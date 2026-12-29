// Retro-DOS
// pci.c: Geräte am PCI-Bus auflisten, in der Form von "lspci -nn"

#include "bios.h"
#include "ids.h"
#include "pcie.h"

// Konfiguration, für alle Geräte gleich
#define PCI_ID     0x00         // Hersteller, darüber Gerät
#define PCI_CLASS  0x08         // Version, darüber 24 Bits Klasse
#define PCI_HEADER 0x0C
#define MANY_FUNCTIONS (1u << 23)

// Beschreibung einer Funktion lesen und die Namen dazu nachschlagen
static void describe(uint32_t bus, uint32_t device, uint32_t function,
                     struct pci_info *p)
{
    uint32_t id = pcie_read_config(bus, device, function, PCI_ID);
    uint32_t c  = pcie_read_config(bus, device, function, PCI_CLASS);
    p->bus       = bus;
    p->device    = device;
    p->function  = function;
    p->vendor_id = id & 0xFFFF;
    p->device_id = id >> 16;
    p->class     = c >> 16;
    p->revision  = c & 0xFF;
    ids_device(IDS_PCI, p->vendor_id, p->device_id, p->vendor, p->name);
    ids_class(IDS_PCI, p->class >> 8, p->class & 0xFF, p->class_name);
}

int pci_device(uint32_t n, struct pci_info *info)
{
    for (uint32_t bus = 0; bus < PCIE_BUSES; bus++)
        for (uint32_t device = 0; device < 32; device++) {
            uint32_t functions = 1;
            for (uint32_t f = 0; f < functions; f++) {
                uint32_t id = pcie_read_config(bus, device, f, PCI_ID);
                if ((id & 0xFFFF) == 0xFFFF || id == 0) continue;
                if (f == 0 && pcie_read_config(bus, device, 0, PCI_HEADER)
                              & MANY_FUNCTIONS)
                    functions = 8;
                if (n-- > 0) continue;
                describe(bus, device, f, info);
                return 0;
            }
        }
    return -1;
}

void pci_list(void)
{
    static struct pci_info p;
    for (uint32_t n = 0; pci_device(n, &p) == 0; n++) {
        print_digits(p.bus, 2);       print(":");
        print_digits(p.device, 2);    print(".");
        print_digits(p.function, 1);
        print(" ");    print(p.class_name[0] ? p.class_name : "Klasse");
        print(" [");   print_digits(p.class, 4);
        print("]: ");
        print(p.vendor[0] ? p.vendor : "Unbekannter Hersteller");
        print(" ");    print(p.name[0] ? p.name : "Unbekanntes Gerät");
        print(" [");   print_digits(p.vendor_id, 4);
        print(":");    print_digits(p.device_id, 4);
        print("]");
        if (p.revision) {
            print(" (rev ");  print_digits(p.revision, 2);  print(")");
        }
        print("\r\n");
    }
}
