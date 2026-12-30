// Retro-DOS
// bios_pi4.c: Raspberry Pi 4B and 400, also QEMU (raspi4b)

#include <stdint.h>
#include "bios.h"
#include "bios_common.h"
#include "console.h"
#include "mailbox.h"
#include "mmu.h"
#include "pcie.h"
#include "sd.h"
#include "serial.h"
#include "timer.h"
#include "usb.h"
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

void pi4_fb_init(void)
{
    // 0–1    30 * 4, 0    size, request
    mbox[0] = 30*4;
    mbox[1] = 0;
    
    // 2–6    0x00048003, 8, 0, 640, 480    visible size
    mbox[2] = 0x00048003;
    mbox[3] = 8;
    mbox[4] = 0;
    mbox[5] = 640;
    mbox[6] = 480;
    
    // 7–11    0x00048004, 8, 0, 640, 480    size in memory
    mbox[7] = 0x00048004;
    mbox[8] = 8;
    mbox[9] = 0;
    mbox[10] = 640;
    mbox[11] = 480;
    
    // 12–15    0x00048005, 4, 0, 32    bits per pixel
    mbox[12] = 0x00048005;
    mbox[13] = 4;
    mbox[14] = 0;
    mbox[15] = 32;
    
    // 16–19    0x00048006, 4, 0, 0    order of the colors
    mbox[16] = 0x00048006;
    mbox[17] = 4;
    mbox[18] = 0;
    mbox[19] = 0;
    
    // 20–24    0x00040001, 8, 0, 4096, 0    create the framebuffer
    mbox[20] = 0x00040001;
    mbox[21] = 8;
    mbox[22] = 0;
    mbox[23] = 4096;
    mbox[24] = 0;
    
    // 25–28    0x00040008, 4, 0, 0    get the bytes per line
    mbox[25] = 0x00040008;
    mbox[26] = 4;
    mbox[27] = 0;
    mbox[28] = 0;
    
    // 29    0    end
    mbox[29] = 0;
    
    console_init();
    if (!mbox_call())
        return;
    
    struct framebuffer fb = {
        .address = mbox[23] & 0x3FFFFFFF,
        .width = 640, .height = 480, .bits = 32,
        .pitch = mbox[28]
    };
    console_attach(&fb);
}

// ---- SD card ----

// The card slot of the Pi 4 is connected to the newer controller EMMC2. QEMU
// however plugs the card into the older one. On a real Pi 4 that one drives the
// WLAN, which we then leave alone
#define EMMC2_BASE  0xFE340000UL
#define EMMC2_CLOCK 12              // the firmware's name for its clock
#define EMMC_BASE   0xFE300000UL
#define EMMC_CLOCK  1
#define SD_VOLTAGE  (128 + 4)       // switch: 0 = 3.3 volts, 1 = 1.8 volts
#define SD_POWER    (128 + 6)       // switch: power for the card

static uint32_t sd_medium = 0;          // number of the card, 0 = none
static uint32_t sd_cards = 0;           // there have been this many
static int      in_qemu;

static int find_sd(void)
{
    uint32_t id = in_qemu ? EMMC_CLOCK : EMMC2_CLOCK;
    // If no card was present at boot, the firmware may have turned off the
    // clock
    mbox_tag(0x00038001, id, 1);
    uint32_t clock = mbox_tag(TAG_CLOCK_RATE, id, 0);
    int r = sd_init(in_qemu ? EMMC_BASE : EMMC2_BASE,
                    clock ? clock : 100000000);
    if (r == SD_OK) sd_medium = ++sd_cards;
    return r;
}

static void sd_error(void)
{
    print("SD card: error in command ");  print_hex(sd_failed_command);
    print(", status ");                     print_hex(sd_failed_status);
    print("\r\n");
}

static void pi4_sd_init(void)
{
    in_qemu = !pcie_present();
    mbox_tag(0x00038041, SD_VOLTAGE, 0);
    mbox_tag(0x00038041, SD_POWER, 1);
    wait(10000);                    // until the voltage is right

    int r = find_sd();
    if (r == SD_NO_CARD) print("No SD card found.\r\n");
    if (r == SD_ERROR) sd_error();
}

// While the card is being inserted, two failures are fine. After that try only
// rarely, because a broken card holds us up for a long time each time
static void sd_poll(void)
{
    static int errors = 0, pause = 0;
    if (sd_medium) {
        if (!sd_present()) sd_medium = 0;
        return;
    }
    if (pause > 0) {
        pause--;
        return;
    }
    int r = find_sd();
    if (r != SD_ERROR) {
        errors = 0;
        return;
    }
    // Power off and on, this takes a confused card back to its initial state
    mbox_tag(0x00038041, SD_POWER, 0);
    wait(20000);
    mbox_tag(0x00038041, SD_POWER, 1);
    if (++errors == 3) sd_error();
    if (errors >= 3) pause = 5;
}

// ---- USB ----

#define VL805_ID 0x34831106             // device and vendor

static int pci_running = 0;             // the bus answers

static void pi4_usb_init(void)
{
    int r = pcie_init();
    if (r == PCIE_MISSING) return;      // QEMU
    if (r != PCIE_OK) {
        print("PCIe: no link, status ");  print_hex(pcie_status());
        print("\r\n");
        return;
    }

    // After the reset the controller has forgotten its program. The firmware
    // loads it again: bus 1, device 0
    mbox_tag(0x00030058, 1u << 20, 0);
    wait(10000);

    pci_running = 1;
    pci_list();
    if (pcie_read_config(1, 0, 0, 0) != VL805_ID) return;
    pcie_enable_device();

    uint32_t version;
    if (!probe_read(PCIE_WINDOW, &version)) {
        print("USB controller: cannot access the registers.\r\n");
        return;
    }
    if (xhci_init(PCIE_WINDOW) != 0) {
        print("USB controller: does not start.\r\n");
        return;
    }
    usb_scan();
}

// ---- Memory and clock ----

static void memory_init(void)
{
    uint64_t memory_end = common_memory_end(0x40000000);

    mmu_map(0, memory_end, MMU_MEMORY);
    mmu_map(memory_end, 0x40000000, MMU_SCREEN);
    mmu_map(0xFC000000, 0x100000000, MMU_DEVICE);
    mmu_map(PCIE_WINDOW, PCIE_WINDOW + 0x40000000, MMU_DEVICE);
    mmu_start(0);
}

// After boot the firmware runs the processor slowly, at 600 MHz on the Pi 4,
// until someone asks for more. If it gets too hot, the firmware slows it down
// by itself
static void clock_up(void)
{
    uint32_t fastest = mbox_tag(TAG_CLOCK_MAX, CLOCK_ARM, 0);
    if (!fastest) return;
    mbox[0] = 9*4;
    mbox[1] = 0;
    mbox[2] = 0x00038002;           // set clock
    mbox[3] = 12;
    mbox[4] = 0;
    mbox[5] = CLOCK_ARM;
    mbox[6] = fastest;
    mbox[7] = 0;                    // raise the voltage to match
    mbox[8] = 0;
    mbox_call();
}

void pi4_init()
{
    mbox_init(MBOX_BASE, 0);
    pi4_uart_init();
    pi4_fb_init();
    memory_init();
    clock_up();
}

static void pi4_find_devices(void)
{
    common_print_speed();
    pi4_sd_init();
    pi4_usb_init();
}



static void pi4_poll_devices(void)
{
    sd_poll();
    usb_poll();
}

// Without a running bus even looking would crash
static int pi4_pci_device(uint32_t n, struct pci_info *info)
{
    return pci_running ? pci_device(n, info) : -1;
}

static uint32_t pi4_medium(int dev)
{
    if (dev == DEV_RAMDISK) return 1;
    return dev == DEV_SD ? sd_medium : usbdisk_medium(dev - DEV_USB);
}

static int pi4_read_block(int dev, uint32_t block, void *buf)
{
    if (dev == DEV_SD)
        return sd_read(block, buf);
    if (dev >= DEV_USB)
        return usbdisk_read(dev - DEV_USB, block, buf);
    if (dev != DEV_RAMDISK)
        return -1;              // no such device

    return ramdisk_read(block, buf);
}

static int pi4_write_block(int dev, uint32_t block, const void *buf)
{
    if (dev == DEV_SD)
        return sd_write(block, buf);
    if (dev >= DEV_USB)
        return usbdisk_write(dev - DEV_USB, block, buf);
    if (dev != DEV_RAMDISK)
        return -1;

    return ramdisk_write(block, buf);
}

const struct bios bios_pi4 = {
    .conout = common_conout,
    .conin  = common_conin,
    .conready = common_conready,
    .init   = pi4_init,
    .find_devices = pi4_find_devices,
    .poll_devices = pi4_poll_devices,
    .medium = pi4_medium,
    .pci_device = pi4_pci_device,
    .usb_device = usb_device_info,
    .free_memory = common_free_memory,
    .read_block = pi4_read_block,
    .write_block = pi4_write_block,
    .column = console_column,
    .graphics = console_graphics,
    .draw = console_draw,
    .read_text = console_read,
    .symbol = common_symbol,
    .set_glyphs = console_set_glyphs,
    .get_glyphs = console_get_glyphs
};
