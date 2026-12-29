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

static void list(uint32_t bus, uint32_t device, uint32_t function)
{
    char vendor[IDS_NAME], name[IDS_NAME], class[IDS_NAME];
    uint32_t id = pcie_read_config(bus, device, function, PCI_ID);
    uint32_t c  = pcie_read_config(bus, device, function, PCI_CLASS);
    ids_device(IDS_PCI, id & 0xFFFF, id >> 16, vendor, name);
    ids_class(IDS_PCI, c >> 24, c >> 16 & 0xFF, class);

    print_digits(bus, 2);     print(":");
    print_digits(device, 2);  print(".");
    print_digits(function, 1);
    print(" ");    print(class[0] ? class : "Klasse");
    print(" [");   print_digits(c >> 16, 4);
    print("]: ");  print(vendor[0] ? vendor : "Unbekannter Hersteller");
    print(" ");    print(name[0] ? name : "Unbekanntes Gerät");
    print(" [");   print_digits(id & 0xFFFF, 4);
    print(":");    print_digits(id >> 16, 4);
    print("]");
    if (c & 0xFF) {
        print(" (rev ");  print_digits(c & 0xFF, 2);  print(")");
    }
    print("\r\n");
}

void pci_list(void)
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
                list(bus, device, f);
            }
        }
}
