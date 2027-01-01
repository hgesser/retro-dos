// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bios_pi4.c: Raspberry Pi 4B and 400, also QEMU (raspi4b)

#include <stdint.h>
#include "bdos.h"
#include "bios.h"
#include "bios_common.h"
#include "console.h"
#include "core.h"
#include "genet.h"
#include "log.h"
#include "mailbox.h"
#include "mmu.h"
#include "pcie.h"
#include "qemunet.h"
#include "qemuusb.h"
#include "rng.h"
#include "sd.h"
#include "serial.h"
#include "timer.h"
#include "usb.h"
#include "wlan.h"
#include "xhci.h"

#define UART_BASE 0xFE201000UL
#define UART_CLOCK 48000000

// GPIO registers
#define GPIO_BASE 0xFE200000UL
#define GPFSEL1   (*(volatile uint32_t *)(GPIO_BASE + 0x04))
#define GPPUD0    (*(volatile uint32_t *)(GPIO_BASE + 0xE4))

// MBOX, communication with the firmware
#define MBOX_BASE   0xFE00B880UL

// FUNCTIONS

void pi4_uart_init()
{
    UART_CR(UART_BASE) = 0;     // turn the UART off
    
    // Switch the pins
    // In GPFSEL1, GPIO 14 (transmit) and 15 (receive) occupy bits 12–14 and
    // 15–17. Both need the value 4 ("ALT0").
    uint32_t v = GPFSEL1;
    v &= ~((7u << 12) | (7u << 15));  // set 6 bits to 0
    v |=  (4u << 12) | (4u << 15);    // insert the new values
    GPFSEL1 = v;
    
    // Pull resistors: in GPPUD0, bits 28–29 belong to GPIO 14 (value 0, none)
    // and 30–31 to GPIO 15 (value 1, up). This way the open receive pin picks
    // up no noise when no adapter is connected.
    v = GPPUD0;
    v &= ~((3u << 28) | (3u << 30));  // clear the fields of GPIO 14 and 15
    v |=  (0u << 28) | (1u << 30);    // 14: no pull, 15: pull-up
    GPPUD0 = v;
    
    serial_setup(UART_BASE, UART_CLOCK);
    serial_add(UART_BASE);
}

// ---- Screen ----

static int in_qemu;
static uint32_t monitor_width, monitor_height;  // 0 = not known

// Ask for a framebuffer of this size, the firmware enlarges it for the monitor. It
// answers with the size that we really get
static int screen_request(uint32_t width, uint32_t height, struct framebuffer *fb)
{
    const uint32_t message[] = {
        0, 0,
        TAG_SET_SCREEN,  8, 0, width, height,   // answer in 5 and 6
        TAG_SET_BUFFER,  8, 0, width, height,
        TAG_SET_DEPTH,   4, 0, 32,
        TAG_SET_ORDER,   4, 0, 0,
        TAG_FRAMEBUFFER, 8, 0, 4096, 0,         // 23 and 24
        TAG_PITCH,       4, 0, 0,               // 28
        0
    };
    _Static_assert(sizeof message <= sizeof mbox, "message too long");
    for (unsigned i = 0; i < sizeof message / 4; i++) mbox[i] = message[i];
    mbox[0] = sizeof message;
    if (!mbox_call()) return 0;
    *fb = (struct framebuffer){
        .address = mbox[23] & 0x3FFFFFFF,
        .width = mbox[5], .height = mbox[6], .bits = 32,
        .pitch = mbox[28]
    };
    return fb->address != 0;
}

static void screen_init(void)
{
    // Later the answer would be the size that we have set
    mbox_tag(TAG_SCREEN_SIZE, 0, 0);
    monitor_width  = mbox[5];
    monitor_height = mbox[6];

    console_init();
    struct framebuffer fb;
    if (screen_request(640, 480, &fb)) console_attach(&fb);
}

// Text and the small graphics have a framebuffer of 640 x 480 pixels, the large
// screen gets another one
static int pi4_graphics(int mode)
{
    int before = console_mode();
    struct screen_size now;
    console_size(&now);
    if (mode == before || !now.width) return before;
    if (mode > 1 || before > 1) {
        uint32_t w = 640, h = 480;
        if (mode > 1) {
            if (in_qemu) {
                w = 1024;
                h = 768;
            } else if (monitor_width >= 640 && monitor_height >= 480) {
                w = monitor_width;
                h = monitor_height;
            }
            uint32_t n = console_divisor(w, h, mode);
            w /= n;
            h /= n;
        }
        struct framebuffer fb;
        // If this does not work, the small one has to do
        if ((!screen_request(w, h, &fb) || fb.address + (uint64_t)fb.pitch * fb.height
                                           > 0x40000000 || !console_use(&fb))
            && screen_request(640, 480, &fb))
            console_use(&fb);
    }
    return console_graphics(mode);
}

// ---- SD card ----

// The card slot of the Pi 4 is connected to the newer controller EMMC2. QEMU
// however plugs the card into the older one. On a real Pi 4 that one drives the
// WLAN, see below
#define EMMC2_BASE  0xFE340000UL
#define EMMC2_CLOCK 12              // the firmware's name for its clock
#define EMMC_BASE   0xFE300000UL
#define EMMC_CLOCK  1
#define SD_VOLTAGE  (128 + 4)       // switch: 0 = 3.3 volts, 1 = 1.8 volts
#define SD_POWER    (128 + 6)       // switch: power for the card

static int pi4_sd_find(void)
{
    uint32_t id = in_qemu ? EMMC_CLOCK : EMMC2_CLOCK;
    // If no card was present at boot, the firmware may have turned off the
    // clock
    mbox_tag(0x00038001, id, 1);
    uint32_t clock = mbox_tag(TAG_CLOCK_RATE, id, 0);
    return sd_init(in_qemu ? EMMC_BASE : EMMC2_BASE,
                   clock ? clock : 100000000);
}

static void pi4_sd_power(int on)
{
    mbox_tag(0x00038041, SD_POWER, on);
}

static const struct sd_slot pi4_sd = { pi4_sd_find, pi4_sd_power };

static void pi4_sd_init(void)
{
    in_qemu = !pcie_present();
    mbox_tag(0x00038041, SD_VOLTAGE, 0);
    pi4_sd_power(1);
    wait(10000);                    // until the voltage is right

    int r = common_sd_find(&pi4_sd);
    if (r == SD_NO_CARD) log_text(LOG_NOTICE, "sd", "no card found");
    if (r == SD_ERROR) common_sd_error(LOG_WARN);
}

// ---- USB ----

#define VL805_ID 0x34831106             // device and vendor

static int pci_running = 0;             // the bus answers

static void pi4_usb_init(void)
{
    int r = pcie_init();
    if (r == PCIE_MISSING) return;      // QEMU
    if (r != PCIE_OK) {
        log_start(LOG_WARN, "pci");
        print("no PCIe link, status ");  print_hex(pcie_status());
        log_end();
        return;
    }

    // After the reset the controller has forgotten its program. The firmware
    // loads it again: bus 1, device 0
    mbox_tag(0x00030058, 1u << 20, 0);
    wait(10000);

    pci_running = 1;
    pci_list(pcie_read_config);
    if (pcie_read_config(1, 0, 0, 0) != VL805_ID) return;
    pcie_enable_device();

    uint32_t version;
    if (!probe_read(PCIE_WINDOW, &version)) {
        log_text(LOG_WARN, "usb", "cannot access the controller");
        return;
    }
    if (xhci_init(PCIE_WINDOW, 0) != 0) {
        log_text(LOG_WARN, "usb", "the controller does not start");
        return;
    }
    usb_scan();
}

// ---- Network ----

#define GENET_BASE  0xFD580000UL
#define RNG_BASE    0xFE104000UL    // random numbers
#define PHY_ADDRESS 1
#define QEMU_USB    0xFE980000UL    // USB controller of the processor

static uint64_t net_memory;             // for packets
static int      net_found;              // there is a controller
static uint8_t  net_mac[6];
static int      net_mac_known;

static void pi4_net_init(void)
{
    if (!net_found) {                   // QEMU
        qemuusb_open(QEMU_USB);         // it can have an adapter there
        return;
    }
    genet_report();
    net_mac_known = common_find_mac(net_mac);
    int r = genet_start(PHY_ADDRESS);
    if (net_mac_known) genet_set_mac(net_mac);      // a reset is behind us
    if (r != 0) {
        log_text(LOG_WARN, "network", "the PHY does not answer");
        return;
    }
    struct net_info info;
    genet_info(&info);
    log_start(LOG_NOTICE, "network");
    print("PHY ");            print_hex(info.phy_id);
    print(" at address ");    print_decimal(info.phy_address);
    log_end();
    genet_use_memory(net_memory);
}

static int pi4_net_device(uint32_t n, struct net_info *info)
{
    if (n == 0 && qemunet_found()) {
        qemunet_info(info);
        return 0;
    }
    if (n > 0 || !net_found) return -1;
    *info = (struct net_info){ .name = "Broadcom GENET",
                               .mac_known = net_mac_known };
    for (int i = 0; i < 6; i++) info->mac[i] = net_mac[i];
    genet_info(info);
    return 0;
}

static int pi4_net_send(uint32_t n, const void *data, uint32_t size)
{
    if (n == 0 && qemunet_found()) return qemunet_send(data, size);
    return n > 0 || !net_found ? ERR_NOT_FOUND : genet_send(data, size);
}

static int pi4_net_receive(uint32_t n, void *data, uint32_t room)
{
    if (n == 0 && qemunet_found()) return qemunet_receive(data, room);
    return n > 0 || !net_found ? ERR_NOT_FOUND : genet_receive(data, room);
}

// ---- Keyboard and mouse ----

// Keyboard and mouse of QEMU are at another USB controller
static int pi4_conready(void)
{
    qemuusb_poll();
    return common_conready();
}

static char pi4_conin(void)
{
    while (!pi4_conready())
        ;
    return common_conin();
}

static int pi4_mouse(struct mouse_event *event)
{
    qemuusb_poll();
    return mouse_read(event);
}

// ---- WLAN ----

// Functions of GPIO 30 to 39, 3 bits each, 7 = the older controller. Pull resistors
// of GPIO 32 to 47, 2 bits each, 0 = none, 1 = up
#define GPFSEL3     (*(volatile uint32_t *)(GPIO_BASE + 0x0C))
#define GPFSEL4     (*(volatile uint32_t *)(GPIO_BASE + 0x10))
#define GPFSEL5     (*(volatile uint32_t *)(GPIO_BASE + 0x14))
#define GPLEV1      (*(volatile uint32_t *)(GPIO_BASE + 0x38))
#define GPPUD2      (*(volatile uint32_t *)(GPIO_BASE + 0xEC))
#define WLAN_POWER  (128 + 1)       // switch of the firmware, like SD_POWER

static void pi4_wlan_power(int on)
{
    mbox_tag(0x00038041, WLAN_POWER, on);
}

static void pi4_wlan_init(void)
{
    if (in_qemu) return;            // the SD card is there
    // GPIO 34 = clock, 35 = command, 36 to 39 = data
    uint32_t v = GPFSEL3;
    for (int pin = 34; pin <= 39; pin++) v |= 7u << 3 * (pin - 30);
    GPFSEL3 = v;
    v = GPPUD2 & ~0x0000FFF0u;
    for (int pin = 35; pin <= 39; pin++) v |= 1u << 2 * (pin - 32);
    GPPUD2 = v;

    uint32_t before[2] = { GPFSEL4, GPFSEL5 };      // for the message below
    // The controller can also be at GPIO 48 to 53 (function 7), but not at both
    for (int pin = 48; pin <= 53; pin++) {
        volatile uint32_t *function = pin < 50 ? &GPFSEL4 : &GPFSEL5;
        int bit = 3 * (pin % 10);
        if ((*function >> bit & 7) == 7) *function = (*function & ~(7u << bit)) | 4u << bit;
    }

    mbox_tag(0x00038001, EMMC_CLOCK, 1);
    struct wlan_slot slot = { EMMC_BASE, mbox_tag(TAG_CLOCK_RATE, EMMC_CLOCK, 0),
                              pi4_wlan_power };
    if (slot.clock == 0) slot.clock = 250000000;
    if (wlan_open(&slot)) return;
    log_start(LOG_NOTICE, "wlan");
    print("pins ");      print_hex(GPFSEL3);
    print(" ");          print_hex(before[0]);
    print(" ");          print_hex(before[1]);
    print(", pulls ");   print_hex(GPPUD2);
    print(", levels ");  print_hex(GPLEV1);
    print(", power ");   print_decimal(mbox_tag(0x00030041, WLAN_POWER, 0));
    log_end();
}

// ---- Memory and clock ----

static void memory_init(void)
{
    common_memory_end(0x40000000);
    // The part behind the new end is mapped without cache below
    uint64_t memory_end = net_memory = common_reserve(GENET_MEMORY);

    mmu_map(MEMORY_START, memory_end, MMU_MEMORY);
    mmu_map(memory_end, 0x40000000, MMU_SCREEN);
    mmu_map(0xFC000000, 0x100000000, MMU_DEVICE);
    mmu_map(PCIE_WINDOW, PCIE_WINDOW + 0x40000000, MMU_DEVICE);

    // The other cores sleep in the firmware until their number n has an address at
    // D8h + 8 * n (cpu-release-addr in the device tree). Later the MMU protects this
    // area. So get core 1 now, it waits at core_entry
    asm volatile("str %0, [%1]; dsb sy; sev" : : "r"(core_entry), "r"(0xD8UL + 8 * 1)
                 : "memory");
    mmu_start(0);
}

static int pi4_start_core(unsigned n)
{
    return n == 1 ? 0 : ERR_NOT_FOUND;  // it is on its way already
}

void pi4_init()
{
    mbox_init(MBOX_BASE, 0);
    pi4_uart_init();
    screen_init();
    memory_init();
    common_full_speed();
}

static void pi4_find_devices(void)
{
    // Hold it still first, the firmware may have started from the network
    net_found = genet_open(GENET_BASE);
    rng_open(RNG_BASE);
    common_print_speed();
    pi4_sd_init();
    pi4_usb_init();
    pi4_net_init();
    pi4_wlan_init();
}

static void pi4_poll_devices(void)
{
    common_sd_poll(&pi4_sd);
    usb_poll();
    genet_poll();
}

// Without a running bus even looking would crash
static int pi4_pci_device(uint32_t n, struct pci_info *info)
{
    return pci_running ? pci_device(pcie_read_config, n, info) : -1;
}

static uint32_t pi4_medium(int dev)
{
    if (dev == DEV_RAMDISK) return 1;
    return dev == DEV_SD ? common_sd_medium() : usbdisk_medium(dev - DEV_USB);
}

const struct bios bios_pi4 = {
    .conout = common_conout,
    .conin  = pi4_conin,
    .conready = pi4_conready,
    .init   = pi4_init,
    .find_devices = pi4_find_devices,
    .poll_devices = pi4_poll_devices,
    .medium = pi4_medium,
    .pci_device = pi4_pci_device,
    .usb_device = usb_device_info,
    .net_device = pi4_net_device,
    .net_send = pi4_net_send,
    .net_receive = pi4_net_receive,
    .free_memory = common_free_memory,
    .read_blocks = common_read_blocks,
    .write_blocks = common_write_blocks,
    .column = console_column,
    .graphics = pi4_graphics,
    .draw = console_draw,
    .draw_picture = console_draw_picture,
    .screen_size = console_size,
    .mouse = pi4_mouse,
    .read_text = console_read,
    .symbol = common_symbol,
    .set_glyphs = console_set_glyphs,
    .get_glyphs = console_get_glyphs,
    .start_core = pi4_start_core
};
