// Retro-DOS
// bios_pi5.c: Raspberry Pi 5 and 500 (Broadcom BCM2712)
//
// This works so far: start, serial ports, screen, RAM disk. SD card and USB
// will follow. Many things can go wrong on a new model, so every step
// reports on the serial ports

#include "bios.h"
#include "bios_common.h"
#include "console.h"
#include "mailbox.h"
#include "mmu.h"
#include "rp1.h"
#include "serial.h"
#include "timer.h"

// The devices in the processor itself are above 64 GB
#define DEVICES_START 0x1000000000UL
#define DEVICES_END   0x1080000000UL

#define MBOX_BASE     0x107C013880UL
#define MBOX_MEMORY   0xC0000000u   // our memory without the cache of the
                                    // graphics processor

// Serial port at the small connector between the HDMI sockets of the Pi 5
#define DEBUG_UART    0x107D001000UL
#define DEBUG_CLOCK   44000000      // if the firmware does not tell it

// The green LED is connected to pin 9 of this GPIO controller, 0 = on
#define GPIO_AON      0x107D517C00UL
#define GPIO_DATA     (*(volatile uint32_t *)(GPIO_AON + 0x04))
#define GPIO_INPUT    (*(volatile uint32_t *)(GPIO_AON + 0x08))
#define LED           (1u << 9)

// Memory below this address belongs to a part of the firmware that keeps running
// (Arm Trusted Firmware)
#define MEMORY_START  0x80000UL

static uintptr_t   rp1;             // address of the RP1, 0 = not found
static const char *rp1_state;
static int         header_uart;     // the port at the 40-pin header works

// ---- LED ----

static void led(int on)
{
    GPIO_INPUT &= ~LED;
    GPIO_DATA = on ? GPIO_DATA & ~LED : GPIO_DATA | LED;
}

// A sign of life that does not need a cable
static void led_blink(void)
{
    for (int i = 0; i < 3; i++) {
        led(0);
        wait(150000);
        led(1);
        wait(150000);
    }
}

// ---- Serial ports ----

static int uart_running(uintptr_t base)
{
    uint32_t control;
    return probe_read(base + 0x30, &control) && control != 0xFFFFFFFF
           && control & 1 && UART_IBRD(base) != 0;
}

// Send something. If it never gets out, the port has no clock, and we would
// wait for it forever later on
static int uart_sends(uintptr_t base)
{
    UART_DR(base) = '\r';
    uint64_t start = micros();
    while (UART_FR(base) & UART_FR_BUSY)
        if (micros() - start > 50000) return 0;
    return 1;
}

// If the firmware is already using the port, its baud rate is right
static void debug_uart_init(void)
{
    if (uart_running(DEBUG_UART)) {
        UART_CR(DEBUG_UART) = UART_CR_ON;
    } else {
        uint32_t clock = mbox_tag(TAG_CLOCK_RATE, CLOCK_UART, 0);
        serial_setup(DEBUG_UART, clock ? clock : DEBUG_CLOCK);
    }
    if (uart_sends(DEBUG_UART)) serial_add(DEBUG_UART);
}

// GPIO 14 (transmit) and 15 (receive) at the 40-pin header, as on the Pi 4. This
// port is in the RP1. With enable_rp1_uart=1 in config.txt the firmware
// switches it on
static void header_uart_init(void)
{
    static const uintptr_t places[] = { RP1_FIRMWARE, RP1_LINUX };
    for (int i = 0; i < 2 && !rp1; i++)
        if (uart_running(places[i] + RP1_UART0)) rp1 = places[i];
    if (!rp1) {
        rp1 = rp1_find(&rp1_state);
        if (rp1 && !uart_running(rp1 + RP1_UART0)) return;
    }
    if (!rp1) return;
    uintptr_t uart = rp1 + RP1_UART0;

    // Function 4 of both pins is this port. The firmware only needs to send, so
    // also make sure that we can receive
    for (int pin = 14; pin <= 15; pin++) {
        volatile uint32_t *function =
            (volatile uint32_t *)(rp1 + RP1_GPIO + 8 * pin + 4);
        volatile uint32_t *pad =
            (volatile uint32_t *)(rp1 + RP1_PADS + 4 * pin + 4);
        // Bits 2-3: pull resistor, 2 = up. Bit 6: input on, bit 7: output off
        if (pin == 14) *pad = *pad & ~(3u << 2 | 1u << 7);
        else           *pad = (*pad & ~(3u << 2)) | 2u << 2 | 1u << 6;
        // Bits 0-4: function, 12-17: 0 = the port decides about the pin
        *function = (*function & ~(0x1Fu | 0x3Fu << 12)) | 4;
    }
    UART_CR(uart) = UART_CR_ON;
    if (uart_sends(uart)) {
        serial_add(uart);
        header_uart = 1;
    }
}

// ---- Reports ----

static void print_address(uint64_t a)
{
    print_hex(a >> 32);
    print_hex((uint32_t)a);
}

static void print_uart(uintptr_t base)
{
    print("divisor ");    print_decimal(UART_IBRD(base));
    print(" + ");         print_decimal(UART_FBRD(base));
    print("/64\r\n");
}

static void print_model(void)
{
    mbox_tag(TAG_BOARD_REVISION, 0, 0);
    if (mbox[1] != 0x80000000) {
        print("Firmware: no answer from the mailbox.\r\n");
        return;
    }
    uint32_t revision = mbox[5], type = revision >> 4 & 0xFF;
    print("Model: Raspberry Pi ");
    print(type == 0x17 ? "5" : type == 0x19 ? "500" :
          type == 0x18 || type == 0x1A ? "Compute Module 5" : "(unknown)");
    print(", revision ");  print_hex(revision);  print("\r\n");
}

// ---- Screen ----

static struct framebuffer screen;       // address = 0: none

// Ask for a framebuffer. The firmware decides about size and depth itself, so
// use what it answers
static int screen_request(uint32_t width, uint32_t height, uint32_t bits)
{
    const uint32_t message[] = {
        0, 0,
        TAG_SET_SCREEN,  8, 0, width, height,   // answer in 5 and 6
        TAG_SET_BUFFER,  8, 0, width, height,   // 10 and 11
        TAG_SET_DEPTH,   4, 0, bits,            // 15
        TAG_SET_ORDER,   4, 0, 0,               // 19
        TAG_SET_OFFSET,  8, 0, 0, 0,            // 23 and 24
        TAG_FRAMEBUFFER, 8, 0, 4096, 0,         // 28 and 29
        TAG_PITCH,       4, 0, 0,               // 33
        0
    };
    _Static_assert(sizeof message <= sizeof mbox, "message too long");
    for (unsigned i = 0; i < sizeof message / 4; i++) mbox[i] = message[i];
    mbox[0] = sizeof message;
    int ok = mbox_call();

    print("Screen: asked for ");  print_decimal(width);
    print(" x ");                 print_decimal(height);
    print(" x ");                 print_decimal(bits);
    print(", got ");              print_decimal(mbox[5]);
    print(" x ");                 print_decimal(mbox[6]);
    print(" (");                  print_decimal(mbox[10]);
    print(" x ");                 print_decimal(mbox[11]);
    print(") x ");                print_decimal(mbox[15]);
    print("\r\nScreen: order "); print_decimal(mbox[19]);
    print(", address ");          print_hex(mbox[28]);
    print(", size ");             print_hex(mbox[29]);
    print(", pitch ");            print_decimal(mbox[33]);
    print(ok ? "\r\n" : ", failed\r\n");
    if (!ok) return 0;

    struct framebuffer f = {
        .address = mbox[28] & 0x3FFFFFFF,
        .width   = mbox[5] < mbox[10] ? mbox[5] : mbox[10],
        .height  = mbox[6] < mbox[11] ? mbox[6] : mbox[11],
        .bits    = mbox[15],
        .swapped = mbox[19] == 1,
        .pitch   = mbox[33],
        .opaque  = 0xFF000000
    };
    // The Pi 500 answers "32 bits" to every request for them, but its lines are
    // only long enough for 16. So compare that, too. And the framebuffer must be
    // behind the RAM disk and below 1 GB
    uint64_t end = f.address + (uint64_t)f.pitch * f.height;
    if (f.address < RAMDISK_BASE + RAMDISK_SIZE || end > 0x40000000) return 0;
    if (f.width < 640 || f.height < 480 || (f.bits != 16 && f.bits != 32)
        || f.pitch < f.width * (f.bits / 8)) return 0;
    screen = f;
    return 1;
}

static void screen_init(void)
{
    mbox_tag(TAG_DISPLAYS, 0, 0);
    print("Screen: monitors ");   print_decimal(mbox[5]);
    mbox_tag(TAG_SCREEN_SIZE, 0, 0);
    uint32_t width = mbox[5], height = mbox[6];
    print(", size ");             print_decimal(width);
    print(" x ");                 print_decimal(height);
    print("\r\n");
    if (width < 640 || height < 480 || width > 7680 || height > 4320) {
        width  = 640;
        height = 480;
    }
    if (!screen_request(width, height, 32) && !screen_request(width, height, 16)) {
        print("Screen: not usable\r\n");
        return;
    }
    mbox_tag(TAG_SET_ALPHA, 2, 0);
    print("Screen: alpha mode "); print_decimal(mbox[5]);
    print("\r\n");
}

// ---- Start ----

static void memory_init(void)
{
    // Do not give the framebuffer to programs, wherever it is
    uint64_t memory_end = common_memory_end(screen.address ? screen.address
                                                           : 0x40000000);
    print("Memory: ");  print_decimal(memory_end >> 20);  print(" MB\r\n");

    mmu_map(MEMORY_START, memory_end, MMU_MEMORY);
    if (memory_end < 0x40000000)
        mmu_map(memory_end, 0x40000000, MMU_SCREEN);
    mmu_map(DEVICES_START, DEVICES_END, MMU_DEVICE);
    if (rp1) {
        uint64_t start = rp1 & ~0x3FFFFFFFUL;
        mmu_map(start, start + 0x40000000, MMU_DEVICE);
    }
    print("Turning on the MMU and the cache ... ");
    mmu_start(1);
    print("done.\r\n");
}

static void pi5_init(void)
{
    console_init();                     // the screen follows later
    mbox_init(MBOX_BASE, MBOX_MEMORY);

    // The port at the header first, because the Pi 500 has no other one. Every
    // message appears before the step that could go wrong
    header_uart_init();
    print("\r\nRetro-DOS is starting.\r\n");
    led_blink();
    print("Debug port ... ");
    debug_uart_init();
    print_uart(DEBUG_UART);

    print("RP1: ");
    if (rp1) print_address(rp1);
    else     print(rp1_state);
    print("\r\nPort at GPIO 14/15: ");
    if (header_uart) print_uart(rp1 + RP1_UART0);
    else             print("not available, needs enable_rp1_uart=1\r\n");
    if (rp1) rp1_report();
    print_model();
    screen_init();
    memory_init();
    if (screen.address) {
        print("Screen: drawing ... ");
        print(console_attach(&screen) ? "done.\r\n" : "failed.\r\n");
    }
}

static void pi5_find_devices(void)
{
    common_print_speed();
    print("SD card and USB are not supported on this model yet.\r\n");
}

static void pi5_poll_devices(void)
{
}

static uint32_t pi5_medium(int dev)
{
    return dev == DEV_RAMDISK;
}

static int pi5_pci_device(uint32_t n, struct pci_info *info)
{
    (void)n;
    (void)info;
    return -1;
}

static int pi5_usb_device(uint32_t n, struct usb_info *info)
{
    (void)n;
    (void)info;
    return -1;
}

static int pi5_read_block(int dev, uint32_t block, void *buf)
{
    return dev == DEV_RAMDISK ? ramdisk_read(block, buf) : -1;
}

static int pi5_write_block(int dev, uint32_t block, const void *buf)
{
    return dev == DEV_RAMDISK ? ramdisk_write(block, buf) : -1;
}

const struct bios bios_pi5 = {
    .conout = common_conout,
    .conin  = common_conin,
    .conready = common_conready,
    .init   = pi5_init,
    .find_devices = pi5_find_devices,
    .poll_devices = pi5_poll_devices,
    .medium = pi5_medium,
    .pci_device = pi5_pci_device,
    .usb_device = pi5_usb_device,
    .free_memory = common_free_memory,
    .read_block = pi5_read_block,
    .write_block = pi5_write_block,
    .column = console_column,
    .graphics = console_graphics,
    .draw = console_draw,
    .read_text = console_read,
    .symbol = common_symbol,
    .set_glyphs = console_set_glyphs,
    .get_glyphs = console_get_glyphs
};
