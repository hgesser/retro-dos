// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bios_common.c: the parts of the BIOS that are the same on all Pi models

#include "bios.h"
#include "bios_common.h"
#include "console.h"
#include "log.h"
#include "mailbox.h"
#include "sd.h"
#include "serial.h"
#include "share.h"
#include "timer.h"
#include "usb.h"
#include "usbkbd.h"

// ---- Console ----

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

void common_screen_put(char c)
{
    show_cursor(0);
    last_output = counter();
    console_put(c);
}

void common_conout(char c)
{
    common_screen_put(c);
    serial_put(c);
}

void common_symbol(uint8_t c)
{
    show_cursor(0);
    last_output = counter();
    console_symbol(c);
    serial_symbol(c);
}

int common_conready(void)
{
    if (keyboard_ready() || share_ready() || serial_ready()) return 1;
    blink_cursor();
    return 0;
}

char common_conin(void)
{
    while (!common_conready())
        ;                       // no key: wait
    if (keyboard_ready()) return keyboard_read();
    if (share_ready()) return share_read();
    return serial_read();
}

// ---- Memory ----

static uint64_t memory_end = RAMDISK_BASE + RAMDISK_SIZE;

uint64_t common_memory_end(uint64_t limit)
{
    uint32_t size = mbox_tag(TAG_ARM_MEMORY, 0, 0);
    uint64_t end  = ((uint64_t)mbox[5] + size) & ~0xFFFUL;
    if (end > limit) end = limit & ~0xFFFUL;
    if (size && end > memory_end) memory_end = end;
    return memory_end;
}

uint64_t common_reserve(uint64_t size)
{
    memory_end = (memory_end & ~(size - 1)) - size;
    return memory_end;
}

void common_free_memory(uint64_t *start, uint64_t *end)
{
    *start = RAMDISK_BASE + RAMDISK_SIZE;
    *end   = memory_end;
}

static void *ramdisk(uint32_t block)
{
    return (void *)(RAMDISK_BASE + (uint64_t)block * BLOCK_SIZE);
}

int common_read_blocks(int dev, uint32_t block, uint32_t count, void *buf)
{
    if (dev >= DEV_USB) return usbdisk_read(dev - DEV_USB, block, count, buf);
    if (dev == DEV_RAMDISK) {
        __builtin_memcpy(buf, ramdisk(block), (uint64_t)count * BLOCK_SIZE);
        return 0;
    }
    if (dev != DEV_SD) return -1;           // no such device
    for (uint8_t *p = buf; count > 0; count--, p += BLOCK_SIZE)
        if (sd_read(block++, p) != 0) return -1;
    return 0;
}

int common_write_blocks(int dev, uint32_t block, uint32_t count, const void *buf)
{
    if (dev >= DEV_USB) return usbdisk_write(dev - DEV_USB, block, count, buf);
    if (dev == DEV_RAMDISK) {
        __builtin_memcpy(ramdisk(block), buf, (uint64_t)count * BLOCK_SIZE);
        return 0;
    }
    if (dev != DEV_SD) return -1;
    for (const uint8_t *p = buf; count > 0; count--, p += BLOCK_SIZE)
        if (sd_write(block++, p) != 0) return -1;
    return 0;
}

// Without this the firmware runs the processor slowly, at 600 MHz on the Pi 4 and at
// 1500 MHz on the Pi 5. Newer firmware waits for up to a minute after the start before it
// does so (initial_turbo in config.txt). If it gets too hot, the firmware still slows it
// down by itself
void common_full_speed(void)
{
    uint32_t fastest = mbox_tag(TAG_CLOCK_MAX, CLOCK_ARM, 0);
    if (fastest) {
        mbox[0] = 9*4;
        mbox[1] = 0;
        mbox[2] = TAG_SET_CLOCK;
        mbox[3] = 12;
        mbox[4] = 0;
        mbox[5] = CLOCK_ARM;
        mbox[6] = fastest;
        mbox[7] = 0;                    // raise the voltage to match
        mbox[8] = 0;
        if (mbox_call() && mbox[6]) return;
    }
    log_text(LOG_NOTICE, "system", "the firmware does not change the clock");
}

// Not what is configured, but what the firmware is measuring right now
void common_print_speed(void)
{
    uint32_t speed = mbox_tag(TAG_CLOCK_MEASURED, CLOCK_ARM, 0);
    if (!speed) return;
    log_start(LOG_NOTICE, "system");
    print("processor at ");  print_decimal((speed + 500000) / 1000000);
    print(" MHz");
    log_end();
}

// ---- SD card ----

static uint32_t sd_medium = 0;          // number of the card, 0 = none
static uint32_t sd_cards = 0;           // there have been this many

int common_sd_find(const struct sd_slot *slot)
{
    int r = slot->find();
    if (r == SD_OK) sd_medium = ++sd_cards;
    return r;
}

void common_sd_error(int level)
{
    log_start(level, "sd");
    print("error in command ");  print_hex(sd_failed_command);
    print(", status ");          print_hex(sd_failed_status);
    log_end();
}

// While the card is being inserted, two failures are fine. After that try only
// rarely, because a broken card holds us up for a long time each time
void common_sd_poll(const struct sd_slot *slot)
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
    int r = common_sd_find(slot);
    if (r != SD_ERROR) {
        errors = 0;
        return;
    }
    // Power off and on, this takes a confused card back to its initial state
    slot->power(0);
    wait(20000);
    slot->power(1);
    if (++errors == 3) common_sd_error(LOG_WARN);
    if (errors >= 3) pause = 5;
}

uint32_t common_sd_medium(void)
{
    return sd_medium;
}

// ---- Network ----

void common_print_mac(const uint8_t *mac)
{
    for (int i = 0; i < 6; i++) {
        if (i) print(":");
        print_digits(mac[i], 2);
    }
}

int common_find_mac(uint8_t *mac)
{
    mbox_tag(TAG_MAC_ADDRESS, 0, 0);
    log_start(LOG_NOTICE, "network");
    print("address from the firmware ");
    print_hex(mbox[1]);             // 80000000 = message understood
    print(" ");
    print_hex(mbox[4]);             // 80000006 = tag answered, 6 bytes
    print(" ");
    int any = 0;
    for (int i = 0; i < 6; i++) {
        mac[i] = mbox[5 + i / 4] >> 8 * (i % 4);
        any |= mac[i];
    }
    common_print_mac(mac);
    log_end();
    return mbox[1] == 0x80000000 && mbox[4] >> 31
           && any && !(mac[0] & 1);     // bit 0 = for groups of receivers
}
