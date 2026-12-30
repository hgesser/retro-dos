// Retro-DOS
// rp1.c: find the RP1 in the Raspberry Pi 5 and 500
//
// So far we only use what the firmware has set up. The registers are almost the
// same as in the Pi 4, see pcie.c

#include "bios.h"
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
    print("PCIe: reset ");     print_hex(v);
    print(", status ");        print_hex(reg(STATUS));
    *(volatile uint32_t *)(PCIE_BASE + DEVICE_SELECT) = 1u << 20;   // bus 1
    print(", device ");        print_hex(reg(DEVICE_CONFIG));
    print(", command ");       print_hex(reg(DEVICE_CONFIG + PCI_COMMAND));
    print("\r\nPCIe: BAR");
    for (uint32_t i = 0; i < 3; i++) {
        print(" ");
        print_hex(reg(DEVICE_CONFIG + 0x10 + 4 * i));
    }
    print("\r\n");
    for (uint32_t i = 0; i < WINDOWS; i++) {
        print("PCIe: window ");  print_decimal(i);
        print(", bus ");         print_hex(reg(WINDOW_BUS_HIGH + 8 * i));
        print(" ");              print_hex(reg(WINDOW_BUS_LOW + 8 * i));
        print(", processor ");   print_hex(reg(WINDOW_CPU_HIGH + 8 * i));
        print(" ");              print_hex(reg(WINDOW_END_HIGH + 8 * i));
        print(" ");              print_hex(reg(WINDOW_CPU + 4 * i));
        print("\r\n");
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
