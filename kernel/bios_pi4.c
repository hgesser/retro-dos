// Retro-DOS
// bios_pi4.c

#include <stdint.h>
#include "bios.h"
#include "console.h"
#include "cp437.h"
#include "mmu.h"
#include "usbkbd.h"
#include "pcie.h"
#include "sd.h"
#include "timer.h"
#include "usb.h"
#include "xhci.h"

#define UART_BASE 0xFE201000UL
#define UART_DR   (*(volatile uint32_t *)(UART_BASE + 0x00))
#define UART_FR   (*(volatile uint32_t *)(UART_BASE + 0x18))

// Baud rate, integer part
#define UART_IBRD (*(volatile uint32_t *)(UART_BASE + 0x24))
// Baud rate, fraction in 1/64
#define UART_FBRD (*(volatile uint32_t *)(UART_BASE + 0x28))
// Data format and buffers
#define UART_LCRH (*(volatile uint32_t *)(UART_BASE + 0x2C))
// On/off
#define UART_CR   (*(volatile uint32_t *)(UART_BASE + 0x30))
// Clear interrupts
#define UART_ICR  (*(volatile uint32_t *)(UART_BASE + 0x44))

// GPIO registers
#define GPIO_BASE 0xFE200000UL
#define GPFSEL1   (*(volatile uint32_t *)(GPIO_BASE + 0x04))
#define GPPUD0    (*(volatile uint32_t *)(GPIO_BASE + 0xE4))

// MBOX, communication with the firmware
#define MBOX_BASE   0xFE00B880UL
#define MBOX_R_DATA (*(volatile uint32_t *)(MBOX_BASE + 0x00))
#define MBOX_R_STAT (*(volatile uint32_t *)(MBOX_BASE + 0x18))
#define MBOX_W_DATA (*(volatile uint32_t *)(MBOX_BASE + 0x20))
#define MBOX_W_STAT (*(volatile uint32_t *)(MBOX_BASE + 0x38))

// The graphics processor writes its answers here
static FOR_DEVICES(16) volatile uint32_t mbox[36];


// FUNCTIONS

void pi4_uart_init()
{
    UART_CR = 0;   // turn the UART off
    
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
    
    UART_ICR = 0x7FF;
    
    // 115200 baud with a 48 MHz clock, because 48,000,000 / (16 × 115,200) =
    // 26.04.
    UART_IBRD = 26; UART_FBRD = 3;
    
    // 8 data bits, no parity, one stop bit, buffers on.
    UART_LCRH = 0x70;
    
    UART_CR = 0x301; // UART, transmit and receive on.
}

static uint64_t counter(void)
{
    uint64_t v;
    asm volatile("mrs %0, cntvct_el0" : "=r"(v));
    return v;
}

static int      cursor_shown = 0;
static uint64_t last_output = 0;

static void show_cursor(int on)
{
    if (on != cursor_shown) console_cursor(on);
    cursor_shown = on;
}

// Blink while a program waits for a key or checks whether there is one. Not
// shortly after output, otherwise it flickers
static void blink_cursor(void)
{
    uint64_t frequency;
    asm volatile("mrs %0, cntfrq_el0" : "=r"(frequency));
    uint64_t t = (counter() - last_output) * 20 / frequency;
    show_cursor(t > 0 && t % 10 < 6);       // twentieths of a second
}

// ---- Serial port: UTF-8 outside, CP437 inside ----

static void serial_send(uint8_t byte)
{
    while (UART_FR & (1 << 5))
        ;                       // transmit buffer full: wait
    UART_DR = byte;
}

static void serial_unicode(uint32_t u)
{
    if (u < 0x80) {
        serial_send(u);
    } else if (u < 0x800) {
        serial_send(0xC0 | u >> 6);
        serial_send(0x80 | (u & 0x3F));
    } else {
        serial_send(0xE0 | u >> 12);
        serial_send(0x80 | (u >> 6 & 0x3F));
        serial_send(0x80 | (u & 0x3F));
    }
}

static void serial_put(uint8_t c)
{
    // The terminal should execute these control characters, our screen shows
    // the others as symbols
    int control = c == '\a' || c == '\b' || c == '\t' || c == '\n'
                  || c == '\r' || c == 0x1B;
    serial_unicode(control ? c : console_unicode(c));
}

static uint8_t serial_char;         // finished character
static int     serial_has_char = 0;

// Is a complete character waiting? Umlauts consist of two bytes, other
// characters of up to four. The first byte tells the length
static int serial_ready(void)
{
    static uint32_t u;
    static int      missing = 0;    // this many bytes are still missing

    while (!serial_has_char && !(UART_FR & (1 << 4))) {
        uint8_t byte = UART_DR;
        if ((byte & 0xC0) == 0x80) {            // continuation
            if (missing == 0) continue;         // without a start: throw it
                                                // away
            u = u << 6 | (byte & 0x3F);
            if (--missing > 0) continue;
            serial_char = cp437_from_unicode(u);
            if (serial_char == 0) serial_char = '?';
        } else if (byte >= 0xC0) {
            missing = byte >= 0xF0 ? 3 : byte >= 0xE0 ? 2 : 1;
            u = byte & (0x3F >> missing);
            continue;
        } else {
            missing = 0;
            serial_char = byte;
        }
        serial_has_char = 1;
    }
    return serial_has_char;
}

// ---- Console ----

static void pi4_conout(char c)
{
    show_cursor(0);
    last_output = counter();

    // send to framebuffer
    console_put(c);

    // send to serial console
    serial_put(c);
}

static void pi4_symbol(uint8_t c)
{
    show_cursor(0);
    last_output = counter();
    console_symbol(c);
    serial_unicode(console_unicode(c));
}

static void mbox_dump(void)
{
    for (uint32_t i = 0; i < mbox[0] / 4 && i < 36; i++) {
        print_hex(i);
        pi4_conout(':');
        pi4_conout(' ');
        print_hex(mbox[i]);
        pi4_conout('\r');
        pi4_conout('\n');
    }
}

static int pi4_conready(void)
{
    if (keyboard_ready() || serial_ready()) return 1;
    blink_cursor();
    return 0;
}

static char pi4_conin(void)
{
    while (!pi4_conready())
        ;                       // no key: wait
    if (keyboard_ready()) return keyboard_read();
    serial_has_char = 0;
    return serial_char;
}




int mbox_call () {
    uint32_t msg = (uint32_t)(uintptr_t)mbox | 8;

    while (MBOX_W_STAT & ( 1u << 31 ))
        ;
    asm volatile("dsb sy");
    MBOX_W_DATA = msg;
    
    for (;;) {
        while (MBOX_R_STAT & (1u << 30))
            ;                           // empty: wait
        if (MBOX_R_DATA == msg)
            break;                      // our acknowledgement
    }
    asm volatile("dsb sy");
    
    return mbox[1] == 0x80000000;
}


void pi4_mbox_test(void)
{
    mbox[0] = 7*4; // total size in bytes
    mbox[1] = 0; // request. After success this is 0x80000000
    mbox[2] = 0x00010002; // tag: "read board revision"
    mbox[3] = 4; // room for the answer in bytes
    mbox[4] = 0; // status of the tag
    mbox[5] = 0; // the answer ends up here
    mbox[6] = 0; // end of the list
    
    mbox_dump();
    mbox_call();
    mbox_dump();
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
    
    if (!mbox_call())
        return;
    
    
    uint32_t fbaddr = mbox[23] & 0x3FFFFFFF;
    uint32_t pitch = mbox[28];
    
    console_init((volatile uint32_t *)(uintptr_t)fbaddr, pitch / 4);
}

// Tag with two values to the firmware, returns the second one of the answer
static uint32_t mbox_tag(uint32_t tag, uint32_t a, uint32_t b)
{
    mbox[0] = 8*4;
    mbox[1] = 0;
    mbox[2] = tag;
    mbox[3] = 8;
    mbox[4] = 0;
    mbox[5] = a;
    mbox[6] = b;
    mbox[7] = 0;
    return mbox_call() ? mbox[6] : 0;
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
    uint32_t clock = mbox_tag(0x00030002, id, 0);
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

// RAM disk: the firmware loads disk.img here
#define RAMDISK_BASE 0x08000000UL   // must match config.txt and the Makefile
#define BLOCK_SIZE   512
#define RAMDISK_SIZE 0x04000000UL   // 64 MB

static uint64_t memory_end = RAMDISK_BASE + RAMDISK_SIZE;

static void memory_init(void)
{
    // A part at the very top belongs to the graphics processor, including the
    // screen. The firmware tells start and size of our part, below 1 GB
    uint32_t size = mbox_tag(0x00010005, 0, 0);
    uint64_t end  = ((uint64_t)mbox[5] + size) & ~0xFFFUL;
    if (size && end > memory_end) memory_end = end;

    mmu_map(0, memory_end, MMU_MEMORY);
    mmu_map(memory_end, 0x40000000, MMU_SCREEN);
    mmu_map(0xFC000000, 0x100000000, MMU_DEVICE);
    mmu_map(PCIE_WINDOW, PCIE_WINDOW + 0x40000000, MMU_DEVICE);
    mmu_start();
}

// After boot the firmware runs the processor slowly, at 600 MHz on the Pi 4,
// until someone asks for more. If it gets too hot, the firmware slows it down
// by itself
#define ARM_CLOCK 3

static void clock_up(void)
{
    uint32_t fastest = mbox_tag(0x00030004, ARM_CLOCK, 0);
    if (!fastest) return;
    mbox[0] = 9*4;
    mbox[1] = 0;
    mbox[2] = 0x00038002;           // set clock
    mbox[3] = 12;
    mbox[4] = 0;
    mbox[5] = ARM_CLOCK;
    mbox[6] = fastest;
    mbox[7] = 0;                    // raise the voltage to match
    mbox[8] = 0;
    mbox_call();
}

void pi4_init()
{
    pi4_uart_init();
    pi4_fb_init();
    memory_init();
    clock_up();
}

static void pi4_find_devices(void)
{
    // Not what is configured, but what the firmware is measuring right now
    uint32_t speed = mbox_tag(0x00030047, ARM_CLOCK, 0);
    if (speed) {
        print("Processor: ");  print_decimal((speed + 500000) / 1000000);
        print(" MHz\r\n");
    }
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

static void pi4_free_memory(uint64_t *start, uint64_t *end)
{
    *start = RAMDISK_BASE + RAMDISK_SIZE;
    *end   = memory_end;
}

static int pi4_read_block(int dev, uint32_t block, void *buf)
{
    if (dev == DEV_SD)
        return sd_read(block, buf);
    if (dev >= DEV_USB)
        return usbdisk_read(dev - DEV_USB, block, buf);
    if (dev != DEV_RAMDISK)
        return -1;              // no such device

    __builtin_memcpy(buf, (const void *)(RAMDISK_BASE
                     + (uint64_t)block * BLOCK_SIZE), BLOCK_SIZE);
    return 0;
}

static int pi4_write_block(int dev, uint32_t block, const void *buf)
{
    if (dev == DEV_SD)
        return sd_write(block, buf);
    if (dev >= DEV_USB)
        return usbdisk_write(dev - DEV_USB, block, buf);
    if (dev != DEV_RAMDISK)
        return -1;

    __builtin_memcpy((void *)(RAMDISK_BASE + (uint64_t)block * BLOCK_SIZE),
                     buf, BLOCK_SIZE);
    return 0;
}

const struct bios bios = {
    .conout = pi4_conout,
    .conin  = pi4_conin,
    .conready = pi4_conready,
    .init   = pi4_init,
    .find_devices = pi4_find_devices,
    .poll_devices = pi4_poll_devices,
    .medium = pi4_medium,
    .pci_device = pi4_pci_device,
    .usb_device = usb_device_info,
    .free_memory = pi4_free_memory,
    .read_block = pi4_read_block,
    .write_block = pi4_write_block,
    .column = console_column,
    .graphics = console_graphics,
    .draw = console_draw,
    .read_text = console_read,
    .symbol = pi4_symbol,
    .set_glyphs = console_set_glyphs,
    .get_glyphs = console_get_glyphs
};
