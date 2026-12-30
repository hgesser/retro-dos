// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// pcie.c: PCI Express in the Raspberry Pi 4 (Broadcom BCM2711)
//
// The bus consists of two parts: bus 0 is only the bridge in the processor, and
// the one device is on bus 1. Addresses on the bus differ from those of the
// processor. Two windows translate them:
//   outbound: 0x6_0000_0000 (processor) -> 0xF800_0000 (bus), 64 MB,
//             so that we can reach the registers of the device
//   inbound:  0 (bus) -> 0 (memory), 4 GB, so that the device itself can
//             read and write memory

#include "bios.h"
#include "pcie.h"
#include "timer.h"

#define PCIE_BASE 0xFD500000UL
#define REG(offset) (*(volatile uint32_t *)(PCIE_BASE + (offset)))

// The bridge is a PCI device itself, its configuration starts at 0
#define LINK_CAPABILITY 0x00B8
#define LINK_CONTROL2   0x00DC
#define ROOT_CONTROL    0x00C8
#define BAR2_ENDIAN     0x0188
#define CLASS_CODE      0x043C

#define MISC_CONTROL    0x4008
#define WINDOW_BUS_LOW  0x400C      // outbound window: address on the bus
#define WINDOW_BUS_HIGH 0x4010
#define BAR1_LOW        0x402C      // inbound window, we only need 2
#define BAR2_LOW        0x4034
#define BAR2_HIGH       0x4038
#define BAR3_LOW        0x403C
#define STATUS          0x4068
#define WINDOW_CPU      0x4070      // outbound window: start and end in MB
#define WINDOW_CPU_HIGH 0x4080
#define WINDOW_END_HIGH 0x4084
#define HARD_DEBUG      0x4204
#define INTERRUPT_CLEAR 0x4308
#define INTERRUPT_MASK  0x4310
#define DEVICE_CONFIG   0x8000      // configuration of the device that
#define DEVICE_SELECT   0x9000      // is selected here
#define RESET           0x9210

// STATUS
#define LINK_UP   (1u << 4 | 1u << 5)
// RESET
#define RESET_DEVICE (1u << 0)
#define RESET_BRIDGE (1u << 1)

#define BUS_ADDRESS 0xF8000000u     // start of the window on the bus
#define WINDOW_MB   64

// Configuration, the same for bridge and device
#define PCI_COMMAND 0x04
#define COMMAND_ON  0x0146          // memory, bus master, report errors
#define PCI_CACHE   0x0C
#define PCI_BAR0    0x10
#define PCI_BAR1    0x14
#define PCI_BUSES   0x18            // from here on only for the bridge
#define PCI_MEMORY  0x20
#define PCI_BRIDGE  0x3C

static void change(uint32_t reg, uint32_t clear, uint32_t set)
{
    REG(reg) = (REG(reg) & ~clear) | set;
    (void)REG(reg);                 // only go on once it has arrived
}

uint32_t pcie_status(void)
{
    return REG(STATUS);
}

int pcie_present(void)
{
    uint32_t v;
    return probe_read(PCIE_BASE + RESET, &v);
}

int pcie_init(void)
{
    if (!pcie_present()) return PCIE_MISSING;

    // Reset everything, the firmware has already used the bus
    change(RESET, 0, RESET_BRIDGE);
    change(RESET, 0, RESET_DEVICE);
    wait(200);
    change(RESET, RESET_BRIDGE, 0);
    change(HARD_DEBUG, 1u << 27, 0);            // transmitter and receiver on
    wait(200);

    // Packets of 128 bytes, the device may access memory, and reading from
    // nowhere returns all ones
    change(MISC_CONTROL, 3u << 20, 1u << 12 | 1u << 13);

    // Inbound window: 2^(17 + 15) bytes = 4 GB from address 0
    REG(BAR2_LOW)  = 17;
    REG(BAR2_HIGH) = 0;
    change(MISC_CONTROL, 31u << 27, 17u << 27);
    change(BAR1_LOW, 0x1F, 0);
    change(BAR3_LOW, 0x1F, 0);

    REG(INTERRUPT_CLEAR) = 0xFFFFFFFF;          // we ask ourselves
    REG(INTERRUPT_MASK)  = 0xFFFFFFFF;

    change(LINK_CAPABILITY, 0xF, 2);            // at most generation 2
    change(LINK_CONTROL2,   0xF, 2);

    // Release the device. It may take 100 ms
    change(RESET, RESET_DEVICE, 0);
    wait(100000);
    uint64_t start = micros();
    while ((REG(STATUS) & LINK_UP) != LINK_UP)
        if (micros() - start > 200000) return PCIE_NO_LINK;

    // Outbound window
    uint32_t first = PCIE_WINDOW >> 20, last = first + WINDOW_MB - 1;
    REG(WINDOW_BUS_LOW)  = BUS_ADDRESS;
    REG(WINDOW_BUS_HIGH) = 0;
    REG(WINDOW_CPU)      = (last & 0xFFF) << 20 | (first & 0xFFF) << 4;
    change(WINDOW_CPU_HIGH, 0xFF, first >> 12);
    change(WINDOW_END_HIGH, 0xFF, last >> 12);

    change(CLASS_CODE,  0xFFFFFF, 0x060400);    // PCI bridge
    change(BAR2_ENDIAN, 0xC, 0);                // lowest byte first
    change(HARD_DEBUG,  0, 1u << 1);

    // Bridge: behind it is bus 1 with the addresses of the window
    change(PCI_CACHE,  0xFF, 64 / 4);
    change(PCI_BUSES,  0xFFFFFF, 1u << 16 | 1u << 8 | 0);
    uint32_t end = BUS_ADDRESS + (WINDOW_MB << 20) - 1;
    REG(PCI_MEMORY) = (end >> 20 << 20) | BUS_ADDRESS >> 16;
    change(PCI_BRIDGE,   0, 1u << 16);
    change(ROOT_CONTROL, 0, 1u << 4);
    REG(PCI_COMMAND) = COMMAND_ON;
    return PCIE_OK;
}

static void select_function(uint32_t bus, uint32_t function)
{
    REG(DEVICE_SELECT) = bus << 20 | function << 12;
    (void)REG(DEVICE_SELECT);
}

uint32_t pcie_read_config(uint32_t bus, uint32_t device, uint32_t function,
                          uint32_t reg)
{
    // Both buses only have device 0, and the bridge only has one function
    if (bus >= PCIE_BUSES || device > 0) return 0xFFFFFFFF;
    if (bus == 0) return function == 0 ? REG(reg) : 0xFFFFFFFF;
    select_function(bus, function);
    return REG(DEVICE_CONFIG + reg);
}

static void write_config(uint32_t reg, uint32_t value)
{
    select_function(1, 0);
    REG(DEVICE_CONFIG + reg) = value;
    (void)REG(DEVICE_CONFIG + reg);
}

void pcie_enable_device(void)
{
    uint32_t cache = pcie_read_config(1, 0, 0, PCI_CACHE);
    write_config(PCI_CACHE, (cache & ~0xFFu) | 64 / 4);
    write_config(PCI_BAR0, BUS_ADDRESS | 4);   // 4 = 64-bit address
    write_config(PCI_BAR1, 0);
    write_config(PCI_COMMAND, COMMAND_ON);
}
