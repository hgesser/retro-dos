// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// phy.c: the chip between the network controller and the cable
//
// Names and bits of the registers as in Linux (include/uapi/linux/mii.h)

#include "phy.h"

#define CONTROL       0
#define STATUS        1
#define ID_HIGH       2
#define ID_LOW        3
#define OFFER         4         // what we can do, up to 100 Mbit/s
#define PARTNER       5         // what the other end can do
#define OFFER_1000    9         // the same for 1000 Mbit/s
#define PARTNER_1000  10

#define CONTROL_NEGOTIATE (1u << 12)
#define CONTROL_RESTART   (1u << 9)
#define STATUS_LINK       (1u << 2)
#define STATUS_AGREED     (1u << 5)

// OFFER and PARTNER
#define CAN_10_FULL   (1u << 6)
#define CAN_100_HALF  (1u << 7)
#define CAN_100_FULL  (1u << 8)
// PARTNER_1000. In OFFER_1000 they are two bits further down
#define CAN_1000_HALF (1u << 10)
#define CAN_1000_FULL (1u << 11)

uint32_t phy_id(const struct phy_bus *bus, uint32_t address)
{
    int high = bus->read(address, ID_HIGH), low = bus->read(address, ID_LOW);
    return high < 0 || low < 0 ? 0xFFFFFFFF
                               : (uint32_t)high << 16 | (uint32_t)low;
}

static int answers(const struct phy_bus *bus, uint32_t address)
{
    uint32_t id = phy_id(bus, address);
    return id != 0 && id != 0xFFFFFFFF;
}

int phy_find(const struct phy_bus *bus, uint32_t first)
{
    if (answers(bus, first)) return first;
    for (uint32_t a = 0; a < PHY_ADDRESSES; a++)
        if (answers(bus, a)) return a;
    return -1;
}

void phy_start(const struct phy_bus *bus, uint32_t address)
{
    bus->write(address, CONTROL, CONTROL_NEGOTIATE | CONTROL_RESTART);
}

void phy_state(const struct phy_bus *bus, uint32_t address,
               struct net_info *info)
{
    info->state = NET_DOWN;
    info->speed = 0;
    info->full_duplex = 0;

    // The link bit remembers an interruption until it is read, so only the
    // second answer is about now
    bus->read(address, STATUS);
    int status = bus->read(address, STATUS);
    if (status < 0 || status == 0xFFFF
        || (status & (STATUS_LINK | STATUS_AGREED))
           != (STATUS_LINK | STATUS_AGREED)) return;

    // The fastest that both ends can do
    uint32_t fast = bus->read(address, PARTNER_1000)
                    & bus->read(address, OFFER_1000) << 2;
    uint32_t slow = bus->read(address, PARTNER) & bus->read(address, OFFER);
    info->state = NET_UP;
    if (fast & (CAN_1000_FULL | CAN_1000_HALF)) {
        info->speed = 1000;
        info->full_duplex = (fast & CAN_1000_FULL) != 0;
    } else if (slow & (CAN_100_FULL | CAN_100_HALF)) {
        info->speed = 100;
        info->full_duplex = (slow & CAN_100_FULL) != 0;
    } else {
        info->speed = 10;
        info->full_duplex = (slow & CAN_10_FULL) != 0;
    }
}
