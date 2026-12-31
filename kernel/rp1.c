// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// rp1.c: find the RP1 in the Raspberry Pi 5 and 500
//
// We use the connection the firmware has set up. The registers are almost the
// same as in the Pi 4, see pcie.c. For the memory window we follow Linux and
// Circle (pcie-brcmstb.c, bcm2712.dtsi, bcmpciehostbridge.cpp)

#include "bios.h"
#include "log.h"
#include "rp1.h"

// The processor has three PCIe controllers, the RP1 is at the third one
#define PCIE_BASE     0x1000120000UL
#define STATUS        0x4068
#define DEVICE_CONFIG 0x8000        // configuration of the device that
#define DEVICE_SELECT 0x9000        // is selected here
#define LINK_UP       (1u << 4 | 1u << 5)

// Four windows through which the processor sees addresses on the bus
#define WINDOWS         4
#define WINDOW_BUS_LOW  0x400C      // address on the bus, 8 bytes per window
#define WINDOW_BUS_HIGH 0x4010
#define WINDOW_CPU      0x4070      // start and end in MB, 4 bytes per window
#define WINDOW_CPU_HIGH 0x4080      // 8 bytes per window
#define WINDOW_END_HIGH 0x4084

// Reset lines of the devices in the processor, number 44 belongs to this
// controller. 32 of them share a block of 0x18 bytes, the state is at 8
#define RESET_STATE 0x1001504338UL  // 0x1001504318 + 0x18 + 8
#define RESET_PCIE  (1u << (44 - 32))

// Windows through which devices on the bus see our memory. "Remap" is the
// address on our side, bit 0 switches the window on
#define BAR2_ENDIAN     0x0188
#define MISC_CONTROL    0x4008
#define MEMORY_WINDOWS  10                          // n = 1 to 10
#define MEMORY_LOW(n)   (((n) <= 3 ? 0x4024 : 0x40B4) + (n) * 8)
#define MEMORY_HIGH(n)  (MEMORY_LOW(n) + 4)
#define REMAP_LOW(n)    (((n) <= 3 ? 0x40A4 : 0x40EC) + (n) * 8)
#define REMAP_HIGH(n)   (REMAP_LOW(n) + 4)
#define SIZE_64GB       21                          // 2^(21 + 15) bytes

#define PCI_BUSES       0x18        // of the bridge: numbers of the buses
#define COMMAND_ON      0x0146      // memory, bus master, report errors

#define RP1_ID      0x00011DE4      // device and vendor
#define PCI_COMMAND 0x04
#define COMMAND_MEMORY (1u << 1)
#define PCI_BAR1    0x14            // the devices, BAR 0 is for interrupts

static uint32_t reg(uint32_t offset)
{
    uint32_t v;
    return probe_read(PCIE_BASE + offset, &v) ? v : 0;
}

void rp1_report(void)
{
    uint32_t v = 0xFFFFFFFF;
    probe_read(RESET_STATE, &v);
    log_start(LOG_NOTICE, "pci");
    print("reset ");           print_hex(v);
    print(", status ");        print_hex(reg(STATUS));
    *(volatile uint32_t *)(PCIE_BASE + DEVICE_SELECT) = 1u << 20;   // bus 1
    print(", device ");        print_hex(reg(DEVICE_CONFIG));
    print(", command ");       print_hex(reg(DEVICE_CONFIG + PCI_COMMAND));
    log_end();
    log_start(LOG_NOTICE, "pci");
    print("BAR");
    for (uint32_t i = 0; i < 3; i++) {
        print(" ");
        print_hex(reg(DEVICE_CONFIG + 0x10 + 4 * i));
    }
    log_end();
    for (uint32_t i = 0; i < WINDOWS; i++) {
        log_start(LOG_NOTICE, "pci");
        print("window ");        print_decimal(i);
        print(", bus ");         print_hex(reg(WINDOW_BUS_HIGH + 8 * i));
        print(" ");              print_hex(reg(WINDOW_BUS_LOW + 8 * i));
        print(", processor ");   print_hex(reg(WINDOW_CPU_HIGH + 8 * i));
        print(" ");              print_hex(reg(WINDOW_END_HIGH + 8 * i));
        print(" ");              print_hex(reg(WINDOW_CPU + 4 * i));
        log_end();
    }
}

uintptr_t rp1_find(const char **reason)
{
    // While the controller is in reset, accessing it could stop the processor
    // for good. So look at the reset line first
    uint32_t v;
    *reason = "PCIe is switched off, pciex4_reset=0 is missing in config.txt";
    if (!probe_read(RESET_STATE, &v) || v & RESET_PCIE) return 0;
    *reason = "no PCIe link";
    if ((reg(STATUS) & LINK_UP) != LINK_UP) return 0;

    *(volatile uint32_t *)(PCIE_BASE + DEVICE_SELECT) = 1u << 20;   // bus 1
    (void)reg(DEVICE_SELECT);
    *reason = "unknown device on the PCIe bus";
    if (reg(DEVICE_CONFIG) != RP1_ID) return 0;
    *reason = "its memory is switched off";
    if (!(reg(DEVICE_CONFIG + PCI_COMMAND) & COMMAND_MEMORY)) return 0;
    uint64_t bus = reg(DEVICE_CONFIG + PCI_BAR1) & ~0xFu;

    // Which window leads there?
    for (uint32_t i = 0; i < WINDOWS; i++) {
        uint32_t limits = reg(WINDOW_CPU + 4 * i);
        uint64_t first = (reg(WINDOW_CPU_HIGH + 8 * i) & 0xFF) << 12
                         | (limits >> 4 & 0xFFF);
        uint64_t last  = (reg(WINDOW_END_HIGH + 8 * i) & 0xFF) << 12
                         | limits >> 20;
        uint64_t start = first << 20, end = (last + 1) << 20;
        uint64_t window = (uint64_t)reg(WINDOW_BUS_HIGH + 8 * i) << 32
                          | (reg(WINDOW_BUS_LOW + 8 * i) & 0xFFF00000);
        if (start < 0x1000000000UL || start >= end) continue;   // not in use
        if (bus < window || bus + RP1_SIZE > window + (end - start)) continue;
        *reason = "found";
        return start + (bus - window);
    }
    *reason = "no PCIe window leads to it";
    return 0;
}

static void set(uint32_t offset, uint32_t value)
{
    *(volatile uint32_t *)(PCIE_BASE + offset) = value;
    (void)reg(offset);                  // only go on once it has arrived
}

static void print_register(const char *name, uint32_t offset)
{
    print(name);
    print_hex(reg(offset));
}

// Configuration of the RP1. The bridge only passes the question on if it knows
// that bus 1 is behind it
static void enable_device(void)
{
    uint32_t buses = reg(PCI_BUSES);
    log_start(LOG_NOTICE, "pci");
    print("bridge ");               print_hex(reg(0));
    print_register(", command ",    PCI_COMMAND);
    print(", buses ");              print_hex(buses);
    set(PCI_BUSES, (buses & 0xFF000000) | 1u << 16 | 1u << 8 | 0);
    set(PCI_COMMAND, (reg(PCI_COMMAND) & 0xFFFF) | COMMAND_ON);

    set(DEVICE_SELECT, 1u << 20);
    uint32_t id = reg(DEVICE_CONFIG);
    log_end();
    log_start(LOG_NOTICE, "pci");
    print("device ");               print_hex(id);
    print_register(", command ",    DEVICE_CONFIG + PCI_COMMAND);
    print_register(", BAR 1 ",      DEVICE_CONFIG + PCI_BAR1);
    if (id == RP1_ID) {
        set(DEVICE_CONFIG + PCI_COMMAND,
            (reg(DEVICE_CONFIG + PCI_COMMAND) & 0xFFFF) | COMMAND_ON);
        print_register(", now ",    DEVICE_CONFIG + PCI_COMMAND);
    } else {
        // Then the firmware must have switched on the bus master, which it needs
        // for USB itself. Restore the numbers it has chosen
        set(PCI_BUSES, buses);
        print(", numbers restored");
    }
    log_end();
}

uint32_t rp1_read_config(uint32_t bus, uint32_t device, uint32_t function,
                         uint32_t offset)
{
    // Both buses only have device 0, and the bridge only has one function
    if (bus > 1 || device > 0 || (bus == 0 && function > 0)) return 0xFFFFFFFF;
    if (bus == 0) return reg(offset);
    set(DEVICE_SELECT, bus << 20 | function << 12);
    return reg(DEVICE_CONFIG + offset);
}

// Pins 42 and 43 switch the power of the USB ports and report an overload.
// Function 2 = the USB controller decides. Bits 12-17: 0 = no exceptions
static void enable_power(uintptr_t rp1)
{
    for (int pin = 42; pin <= 43; pin++) {
        volatile uint32_t *function =
            (volatile uint32_t *)(rp1 + RP1_GPIO + 0x8000 + 8 * (pin - 34) + 4);
        log_start(LOG_NOTICE, "usb");
        print("power: pin ");      print_decimal(pin);
        print(", function ");      print_hex(*function);
        if ((*function & (0x1F | 0x3F << 12)) != 2) {
            *function = (*function & ~(0x1Fu | 0x3Fu << 12)) | 2;
            print(", now ");       print_hex(*function);
        }
        log_end();
    }
}

// Does this window share addresses on the bus with ours for the memory?
static int overlaps(int n)
{
    uint32_t low = reg(MEMORY_LOW(n)), code = low & 0x1F;
    if (code == 0) return 0;            // off
    uint64_t start = (uint64_t)reg(MEMORY_HIGH(n)) << 32 | (low & ~0x1Fu);
    uint64_t size  = 1UL << (code >= 0x1C ? code - 0x1C + 12 : code + 15);
    return start < RP1_MEMORY + (1UL << (SIZE_64GB + 15))
           && start + size > RP1_MEMORY;
}

void rp1_open_memory(uintptr_t rp1)
{
    log_start(LOG_NOTICE, "pci");
    print("memory control ");  print_hex(reg(MISC_CONTROL));
    log_end();
    for (int n = 1; n <= MEMORY_WINDOWS; n++) {
        if (n != 2 && !(reg(MEMORY_LOW(n)) & 0x1F)) continue;   // off
        log_start(LOG_NOTICE, "pci");
        print("memory ");            print_decimal(n);
        print_register(", bus ",     MEMORY_HIGH(n));
        print_register(" ",          MEMORY_LOW(n));
        print_register(", remap ",   REMAP_HIGH(n));
        print_register(" ",          REMAP_LOW(n));
        log_end();
    }
    enable_device();

    // Window 2 is for the memory: 64 GB on the bus from RP1_MEMORY are ours from
    // 0. The others must not overlap with it
    for (int n = 1; n <= MEMORY_WINDOWS; n++)
        if (n != 2 && overlaps(n))
            set(MEMORY_LOW(n), reg(MEMORY_LOW(n)) & ~0x1Fu);
    set(MEMORY_LOW(2),  (uint32_t)RP1_MEMORY | SIZE_64GB);
    set(MEMORY_HIGH(2), RP1_MEMORY >> 32);
    set(REMAP_HIGH(2),  0);
    set(REMAP_LOW(2),   1);
    // Devices may access memory, reading from nowhere returns all ones
    set(MISC_CONTROL, (reg(MISC_CONTROL) & ~(31u << 27))
                      | (uint32_t)SIZE_64GB << 27 | 1u << 12 | 1u << 13);
    set(BAR2_ENDIAN, reg(BAR2_ENDIAN) & ~0xCu);     // lowest byte first
    enable_power(rp1);
}
