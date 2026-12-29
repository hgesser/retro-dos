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

// Baudrate, ganzer Teil
#define UART_IBRD (*(volatile uint32_t *)(UART_BASE + 0x24))
// Baudrate, Bruchteil in 1/64
#define UART_FBRD (*(volatile uint32_t *)(UART_BASE + 0x28))
// Datenformat und Puffer
#define UART_LCRH (*(volatile uint32_t *)(UART_BASE + 0x2C))
// Ein/Aus
#define UART_CR   (*(volatile uint32_t *)(UART_BASE + 0x30))
// Interrupts löschen
#define UART_ICR  (*(volatile uint32_t *)(UART_BASE + 0x44))

// GPIO-Register
#define GPIO_BASE 0xFE200000UL
#define GPFSEL1   (*(volatile uint32_t *)(GPIO_BASE + 0x04))
#define GPPUD0    (*(volatile uint32_t *)(GPIO_BASE + 0xE4))

// MBOX, Kommunikation mit Firmware
#define MBOX_BASE   0xFE00B880UL
#define MBOX_R_DATA (*(volatile uint32_t *)(MBOX_BASE + 0x00))
#define MBOX_R_STAT (*(volatile uint32_t *)(MBOX_BASE + 0x18))
#define MBOX_W_DATA (*(volatile uint32_t *)(MBOX_BASE + 0x20))
#define MBOX_W_STAT (*(volatile uint32_t *)(MBOX_BASE + 0x38))

// Hier schreibt der Grafikprozessor seine Antworten hinein
static FOR_DEVICES(16) volatile uint32_t mbox[36];


// FUNCTIONS

void pi4_uart_init()
{
    UART_CR = 0;   // UART ausschalten
    
    // Pins umschalten
    // GPIO 14 (senden) und 15 (empfangen) belegen in
    // GPFSEL1 die Bits 12–14 und 15–17. Beide brauchen
    // den Wert 4 („ALT0“).
    uint32_t v = GPFSEL1;
    v &= ~((7u << 12) | (7u << 15));  // 6 Bits auf 0 setzen
    v |=  (4u << 12) | (4u << 15);    // neue Werte eintragen
    GPFSEL1 = v;
    
    // Pull-Widerstände: In GPPUD0 gehören die Bits 28–29
    // zu GPIO 14 (Wert 0, keiner) und 30–31 zu GPIO 15
    // (Wert 1, nach oben). So fängt der offene Empfangspin
    // ohne Adapter keine Störungen ein.
    v = GPPUD0;
    v &= ~((3u << 28) | (3u << 30));  // Felder von GPIO 14 und 15 löschen
    v |=  (0u << 28) | (1u << 30);    // 14: kein Pull, 15: Pull-up
    GPPUD0 = v;
    
    UART_ICR = 0x7FF;
    
    // 115200 Baud bei 48 MHz Takt, denn
    // 48.000.000 / (16 × 115.200) = 26,04.
    UART_IBRD = 26; UART_FBRD = 3;
    
    // 8 Datenbits, keine Parität, ein Stoppbit, Puffer an.
    UART_LCRH = 0x70;
    
    UART_CR = 0x301; // UART, Senden und Empfangen an.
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

// Blinken, solange ein Programm auf eine Taste wartet oder nachsieht, ob
// eine da ist. Kurz nach einer Ausgabe noch nicht, sonst flackert es
static void blink_cursor(void)
{
    uint64_t frequency;
    asm volatile("mrs %0, cntfrq_el0" : "=r"(frequency));
    uint64_t t = (counter() - last_output) * 20 / frequency;
    show_cursor(t > 0 && t % 10 < 6);       // Zwanzigstelsekunden
}

// ---- Serielle Schnittstelle: außen UTF-8, innen CP437 ----

static void serial_send(uint8_t byte)
{
    while (UART_FR & (1 << 5))
        ;                       // Sendepuffer voll: warten
    UART_DR = byte;
}

static void serial_put(uint8_t c)
{
    // Diese Steuerzeichen soll das Terminal ausführen, die anderen
    // zeigt unser Bildschirm als Symbole
    int control = c == '\a' || c == '\b' || c == '\t' || c == '\n'
                  || c == '\r' || c == 0x1B;
    uint32_t u = control ? c : cp437_glyph(c);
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

static uint8_t serial_char;         // fertiges Zeichen
static int     serial_has_char = 0;

// Liegt ein ganzes Zeichen bereit? Umlaute bestehen aus zwei Bytes, andere
// Zeichen aus bis zu vier. Das erste nennt die Länge
static int serial_ready(void)
{
    static uint32_t u;
    static int      missing = 0;    // so viele Bytes fehlen noch

    while (!serial_has_char && !(UART_FR & (1 << 4))) {
        uint8_t byte = UART_DR;
        if ((byte & 0xC0) == 0x80) {            // Fortsetzung
            if (missing == 0) continue;         // ohne Anfang: wegwerfen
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

// ---- Konsole ----

static void pi4_conout(char c)
{
    show_cursor(0);
    last_output = counter();

    // send to framebuffer
    console_put(c);

    // send to serial console
    serial_put(c);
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
        ;                       // keine Taste: warten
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
            ;                           // leer: warten
        if (MBOX_R_DATA == msg)
            break;                      // unsere Quittung
    }
    asm volatile("dsb sy");
    
    return mbox[1] == 0x80000000;
}


void pi4_mbox_test(void)
{
    mbox[0] = 7*4; // Gesamtgröße in Bytes
    mbox[1] = 0; // Anfrage. Nach Erfolg steht hier 0x80000000
    mbox[2] = 0x00010002; // Tag: „Board-Revision lesen“
    mbox[3] = 4; // Platz für die Antwort in Bytes
    mbox[4] = 0; // Status des Tags
    mbox[5] = 0; // hier landet die Antwort
    mbox[6] = 0; // Ende der Liste
    
    mbox_dump();
    mbox_call();
    mbox_dump();
}




void pi4_fb_init(void)
{
    // 0–1    30 * 4, 0    Größe, Anfrage
    mbox[0] = 30*4;
    mbox[1] = 0;
    
    // 2–6    0x00048003, 8, 0, 640, 480    sichtbare Größe
    mbox[2] = 0x00048003;
    mbox[3] = 8;
    mbox[4] = 0;
    mbox[5] = 640;
    mbox[6] = 480;
    
    // 7–11    0x00048004, 8, 0, 640, 480    Größe im Speicher
    mbox[7] = 0x00048004;
    mbox[8] = 8;
    mbox[9] = 0;
    mbox[10] = 640;
    mbox[11] = 480;
    
    // 12–15    0x00048005, 4, 0, 32    Bits pro Pixel
    mbox[12] = 0x00048005;
    mbox[13] = 4;
    mbox[14] = 0;
    mbox[15] = 32;
    
    // 16–19    0x00048006, 4, 0, 0    Farbreihenfolge
    mbox[16] = 0x00048006;
    mbox[17] = 4;
    mbox[18] = 0;
    mbox[19] = 0;
    
    // 20–24    0x00040001, 8, 0, 4096, 0    Framebuffer anlegen
    mbox[20] = 0x00040001;
    mbox[21] = 8;
    mbox[22] = 0;
    mbox[23] = 4096;
    mbox[24] = 0;
    
    // 25–28    0x00040008, 4, 0, 0    Bytes pro Zeile abfragen
    mbox[25] = 0x00040008;
    mbox[26] = 4;
    mbox[27] = 0;
    mbox[28] = 0;
    
    // 29    0    Ende
    mbox[29] = 0;
    
    if (!mbox_call())
        return;
    
    
    uint32_t fbaddr = mbox[23] & 0x3FFFFFFF;
    uint32_t pitch = mbox[28];
    
    console_init((volatile uint32_t *)(uintptr_t)fbaddr, pitch / 4);
}

// Tag mit zwei Werten an die Firmware, liefert den zweiten der Antwort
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

// ---- SD-Karte ----

// Der Kartenschacht des Pi 4 hängt am neueren Controller EMMC2. QEMU steckt
// die Karte dagegen an den älteren. Beim echten Pi 4 hängt dort das WLAN,
// den lassen wir dann in Ruhe
#define EMMC2_BASE  0xFE340000UL
#define EMMC2_CLOCK 12              // so heißt sein Takt bei der Firmware
#define EMMC_BASE   0xFE300000UL
#define EMMC_CLOCK  1
#define SD_VOLTAGE  (128 + 4)       // Schalter: 0 = 3,3 Volt, 1 = 1,8 Volt
#define SD_POWER    (128 + 6)       // Schalter: Strom für die Karte

static uint32_t sd_medium = 0;          // Nummer der Karte, 0 = keine
static uint32_t sd_cards = 0;           // so viele waren es schon
static int      in_qemu;

static int find_sd(void)
{
    uint32_t id = in_qemu ? EMMC_CLOCK : EMMC2_CLOCK;
    // Ohne Karte beim Start kann die Firmware den Takt abgeschaltet haben
    mbox_tag(0x00038001, id, 1);
    uint32_t clock = mbox_tag(0x00030002, id, 0);
    int r = sd_init(in_qemu ? EMMC_BASE : EMMC2_BASE,
                    clock ? clock : 100000000);
    if (r == SD_OK) sd_medium = ++sd_cards;
    return r;
}

static void sd_error(void)
{
    print("SD-Karte: Fehler bei Befehl ");  print_hex(sd_failed_command);
    print(", Status ");                     print_hex(sd_failed_status);
    print("\r\n");
}

static void pi4_sd_init(void)
{
    in_qemu = !pcie_present();
    mbox_tag(0x00038041, SD_VOLTAGE, 0);
    mbox_tag(0x00038041, SD_POWER, 1);
    wait(10000);                    // bis die Spannung stimmt

    int r = find_sd();
    if (r == SD_NO_CARD) print("Keine SD-Karte gefunden.\r\n");
    if (r == SD_ERROR) sd_error();
}

// Beim Einschieben darf es zweimal misslingen. Danach nur noch selten
// probieren, denn eine defekte Karte hält uns jedes Mal lange auf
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
    // Strom aus und an, das bringt eine verwirrte Karte zurück an den Anfang
    mbox_tag(0x00038041, SD_POWER, 0);
    wait(20000);
    mbox_tag(0x00038041, SD_POWER, 1);
    if (++errors == 3) sd_error();
    if (errors >= 3) pause = 5;
}

// ---- USB ----

#define VL805_ID 0x34831106             // Gerät und Hersteller

static int pci_running = 0;             // der Bus antwortet

static void pi4_usb_init(void)
{
    int r = pcie_init();
    if (r == PCIE_MISSING) return;      // QEMU
    if (r != PCIE_OK) {
        print("PCIe: keine Verbindung, Status ");  print_hex(pcie_status());
        print("\r\n");
        return;
    }

    // Der Controller hat nach dem Reset sein Programm vergessen. Die
    // Firmware lädt es ihm wieder: Bus 1, Gerät 0
    mbox_tag(0x00030058, 1u << 20, 0);
    wait(10000);

    pci_running = 1;
    pci_list();
    if (pcie_read_config(1, 0, 0, 0) != VL805_ID) return;
    pcie_enable_device();

    uint32_t version;
    if (!probe_read(PCIE_WINDOW, &version)) {
        print("USB-Controller: Register nicht erreichbar.\r\n");
        return;
    }
    if (xhci_init(PCIE_WINDOW) != 0) {
        print("USB-Controller: startet nicht.\r\n");
        return;
    }
    usb_scan();
}

// ---- Speicher und Takt ----

// RAM-Disk: Die Firmware lädt disk.img hierher
#define RAMDISK_BASE 0x08000000UL   // muss zu config.txt und Makefile passen
#define BLOCK_SIZE   512
#define RAMDISK_SIZE 0x04000000UL   // 64 MB

static uint64_t memory_end = RAMDISK_BASE + RAMDISK_SIZE;

static void memory_init(void)
{
    // Ganz oben gehört ein Teil dem Grafikprozessor, auch der Bildschirm. Die
    // Firmware nennt Anfang und Größe unseres Teils, unterhalb von 1 GB
    uint32_t size = mbox_tag(0x00010005, 0, 0);
    uint64_t end  = ((uint64_t)mbox[5] + size) & ~0xFFFUL;
    if (size && end > memory_end) memory_end = end;

    mmu_map(0, memory_end, MMU_MEMORY);
    mmu_map(memory_end, 0x40000000, MMU_SCREEN);
    mmu_map(0xFC000000, 0x100000000, MMU_DEVICE);
    mmu_map(PCIE_WINDOW, PCIE_WINDOW + 0x40000000, MMU_DEVICE);
    mmu_start();
}

// Die Firmware lässt den Prozessor nach dem Start langsam laufen, beim Pi 4
// mit 600 MHz, bis jemand mehr verlangt. Wird er zu heiß, bremst sie ihn
// von selbst
#define ARM_CLOCK 3

static void clock_up(void)
{
    uint32_t fastest = mbox_tag(0x00030004, ARM_CLOCK, 0);
    if (!fastest) return;
    mbox[0] = 9*4;
    mbox[1] = 0;
    mbox[2] = 0x00038002;           // Takt setzen
    mbox[3] = 12;
    mbox[4] = 0;
    mbox[5] = ARM_CLOCK;
    mbox[6] = fastest;
    mbox[7] = 0;                    // Spannung passend dazu erhöhen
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
    // Nicht was eingestellt ist, sondern was die Firmware gerade misst
    uint32_t speed = mbox_tag(0x00030047, ARM_CLOCK, 0);
    if (speed) {
        print("Prozessor: ");  print_decimal((speed + 500000) / 1000000);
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

// Ohne laufenden Bus würde schon das Nachsehen abstürzen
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
        return -1;              // Gerät gibt es nicht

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
    .read_text = console_read
};
