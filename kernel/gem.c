// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// gem.c: network controller of type Cadence GEM
//
// Registers as in Linux (drivers/net/ethernet/cadence/macb.h). So far only the
// connection to the PHY, no packets yet

#include "bios.h"
#include "gem.h"
#include "phy.h"
#include "timer.h"

#define REG(offset)  (*(volatile uint32_t *)(gem + (offset)))
#define CONTROL      0x000
#define CONFIG       0x004
#define STATUS       0x008
#define PHY_ACCESS   0x034
#define MAC_LOW      0x088          // first four bytes, writing them switches
#define MAC_HIGH     0x08C          // the address off, the last two back on
#define VERSION      0x0FC          // bits 16-27: type, from 2 on a GEM
#define DESIGN1      0x280          // what this controller can do
#define DESIGN6      0x294

#define CONTROL_PHY  (1u << 4)      // the lines to the PHY are on
#define STATUS_IDLE  (1u << 2)      // nothing is on its way to the PHY
#define PHY_CLOCK(n) ((uint32_t)(n) << 18)
#define PHY_CLOCK_96 5              // divide 200 MHz by 96, at most 2.5 allowed

// PHY_ACCESS: always these bits, then the direction, address and register
#define ACCESS       (1u << 30 | 2u << 16)
#define ACCESS_READ  (2u << 28)
#define ACCESS_WRITE (1u << 28)

static uintptr_t gem;
static int       phy = -1;          // address, -1 = none

static int phy_idle(void)
{
    uint64_t start = micros();
    while (!(REG(STATUS) & STATUS_IDLE))
        if (micros() - start > 10000) return 0;
    return 1;
}

static int read_phy(uint32_t address, uint32_t reg)
{
    if (!phy_idle()) return -1;
    REG(PHY_ACCESS) = ACCESS | ACCESS_READ | address << 23 | reg << 18;
    return phy_idle() ? (int)(REG(PHY_ACCESS) & 0xFFFF) : -1;
}

static void write_phy(uint32_t address, uint32_t reg, uint16_t value)
{
    if (!phy_idle()) return;
    REG(PHY_ACCESS) = ACCESS | ACCESS_WRITE | address << 23 | reg << 18 | value;
    phy_idle();
}

static const struct phy_bus bus = { read_phy, write_phy };

int gem_open(uintptr_t base)
{
    uint32_t version;
    if (!probe_read(base + VERSION, &version) || version == 0xFFFFFFFF
        || (version >> 16 & 0xFFF) < 2) return 0;
    gem = base;
    REG(CONTROL) = 0;
    (void)REG(CONTROL);             // only go on once it has arrived
    return 1;
}

void gem_report(void)
{
    print("version ");     print_hex(REG(VERSION));
    print(", config ");    print_hex(REG(CONFIG));
    print(", status ");    print_hex(REG(STATUS));
    print(", design ");    print_hex(REG(DESIGN1));
    print(" ");            print_hex(REG(DESIGN6));
}

int gem_get_mac(uint8_t *mac)
{
    uint32_t low = REG(MAC_LOW), high = REG(MAC_HIGH);
    for (int i = 0; i < 4; i++) mac[i] = low >> 8 * i;
    for (int i = 0; i < 2; i++) mac[4 + i] = high >> 8 * i;
    return (low != 0 || (high & 0xFFFF) != 0) && !(mac[0] & 1);
}

void gem_set_mac(const uint8_t *mac)
{
    REG(MAC_LOW)  = (uint32_t)mac[3] << 24 | mac[2] << 16 | mac[1] << 8 | mac[0];
    REG(MAC_HIGH) = mac[5] << 8 | mac[4];
}

int gem_start(uint32_t address)
{
    REG(CONFIG)  = (REG(CONFIG) & ~PHY_CLOCK(7)) | PHY_CLOCK(PHY_CLOCK_96);
    REG(CONTROL) = CONTROL_PHY;
    // After a reset the PHY needs a moment
    uint64_t start = micros();
    while ((phy = phy_find(&bus, address)) < 0)
        if (micros() - start > 200000) return -1;
    phy_start(&bus, phy);
    return 0;
}

void gem_info(struct net_info *info)
{
    info->state = NET_NO_PHY;
    if (phy < 0) return;
    info->phy_address = phy;
    info->phy_id = phy_id(&bus, phy);
    phy_state(&bus, phy, info);
}
