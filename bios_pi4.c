// Retro-DOS
// bios_pi4.c

#include <stdint.h>
#include "bios.h"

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

#define FB_MAX_COL 80
#define FB_MAX_ROW 30
#define FONT_W 8
#define FONT_H 16

static volatile uint32_t mbox[36] __attribute__((aligned(16)));

static const uint8_t font[256 * 16] = {
#embed "fonts/spleen-8x16-cp437.raw"
};

static volatile uint32_t *fb;
static uint32_t fb_stride;      // Pixel pro Zeile

static int cur_col = 0;
static int cur_row = 0;
static uint8_t cur_attr = 0x1F;  // weiß auf dunkelblau

// Textpuffer: maßgeblicher Bildschirminhalt, der Framebuffer
// ist nur sein Abbild. Aufbau wie beim PC (B800:0000).
struct cell {
    uint8_t ch;
    uint8_t attr;       // Bits 0–3: Vordergrund, 4–7: Hintergrund
};
static struct cell screen[FB_MAX_ROW][FB_MAX_COL];

// die 16 klassischen VGA-Farben, 0x00RRGGBB
static const uint32_t palette[16] = {
    0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
    0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
    0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
    0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF,
};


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

void fb_conout(char c);

static void pi4_conout(char c)
{
    // send to framebuffer
    fb_conout(c);

    // send to serial console
    while (UART_FR & (1 << 5))
        ;                       // Sendepuffer voll: warten
    UART_DR = (uint8_t)c;
}

void print_hex(uint32_t v)
{
    for (int shift = 28; shift >= 0; shift -= 4)
        pi4_conout("0123456789ABCDEF"[(v >> shift) & 0xF]);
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

static char pi4_conin(void)
{
    while (UART_FR & (1 << 4))
        ;                       // Empfangspuffer leer: warten
    return UART_DR & 0xFF;
}

static int pi4_conready(void)
{
    return !(UART_FR & (1 << 4));
}




int mbox_call () {
    uint32_t msg = (uint32_t)(uintptr_t)mbox | 8;

    while (MBOX_W_STAT & ( 1u << 31 ))
        ;
    MBOX_W_DATA = msg;
    
    for (;;) {
        while (MBOX_R_STAT & (1u << 30))
            ;                           // leer: warten
        if (MBOX_R_DATA == msg)
            break;                      // unsere Quittung
    }
    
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




static void fb_glyph(int x, int y, const uint8_t *glyph,
                     uint32_t fg, uint32_t bg)
{
    // 16 Zeilen, je 8 Spalten:
    //   Bit gesetzt?  glyph[zeile] & (0x80 >> spalte)
    //   Pixel liegt bei (x + spalte, y + zeile)
    for (int row=0; row<16; row++)
        for (int col=0; col<8; col++)
            if (glyph[row] & (0x80>>col))
                fb[x+col + fb_stride*(y+row)] = fg;
            else
                fb[x+col + fb_stride*(y+row)] = bg;
}

static void fb_char(int x, int y, char c,
                     uint32_t fg, uint32_t bg)
{
    const uint8_t *glyph = &font[(uint8_t)c * 16];
    fb_glyph(x, y, glyph, fg, bg);
    
}

// eine Zelle des Textpuffers auf den Schirm bringen
static void fb_draw_cell(int col, int row)
{
    struct cell z = screen[row][col];
    fb_char(col * FONT_W, row * FONT_H, z.ch,
            palette[z.attr & 0x0F], palette[z.attr >> 4]);
}

// alle Zellen neu zeichnen
static void fb_redraw(void)
{
    for (int row=0; row<FB_MAX_ROW; row++)
        for (int col=0; col<FB_MAX_COL; col++)
            fb_draw_cell(col, row);
}

// Zeile im Textpuffer mit Leerzeichen in aktueller Farbe füllen
static void clear_row(int row)
{
    for (int col=0; col<FB_MAX_COL; col++) {
        screen[row][col].ch   = ' ';
        screen[row][col].attr = cur_attr;
    }
}

static void copy_up(volatile void *dst, volatile void *src, uint64_t bytes)
{
    asm volatile(
        "1: ldp  x3, x4, [%1], #16  \n"   // 16 Bytes lesen, src += 16
        "   stp  x3, x4, [%0], #16  \n"   // 16 Bytes schreiben, dst += 16
        "   subs %2, %2, #16        \n"
        "   b.ne 1b                 \n"
        : "+r"(dst), "+r"(src), "+r"(bytes)
        :
        : "x3", "x4", "cc", "memory");
}

// alles eine Zeile nach oben, letzte Zeile leeren
static void fb_scroll(void)
{
    for (int row=1; row<FB_MAX_ROW; row++)
        for (int col=0; col<FB_MAX_COL; col++)
            screen[row-1][col] = screen[row][col];
    clear_row(FB_MAX_ROW-1);
    copy_up(fb, fb + FONT_H * fb_stride,
                (FB_MAX_ROW-1) * FONT_H * fb_stride * 4);
    for (int col=0; col<FB_MAX_COL; col++)
        fb_draw_cell(col, FB_MAX_ROW-1);
}


void fb_conout(char c)
{
    // Check if we have a framebuffer
    if (fb == 0) return;
    
    // Check control characters
    switch (c) {
        case '\r':
            cur_col = 0;
            return;
        case '\n':
            cur_row++;
            goto check_scroll;
        case '\b':
            if (cur_col>0) cur_col--;
            return;
    }

    screen[cur_row][cur_col].ch   = (uint8_t)c;
    screen[cur_row][cur_col].attr = cur_attr;
    fb_draw_cell(cur_col, cur_row);
    cur_col++;
    if (cur_col >= FB_MAX_COL) {
        cur_col = 0;
        cur_row++;
    }

check_scroll:
    if (cur_row >= FB_MAX_ROW) {
        fb_scroll();
        cur_row--;
    }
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
    
    fb = (volatile uint32_t *)(uintptr_t)(fbaddr);
    fb_stride = pitch / 4;
    
    
    // Textpuffer leeren und anzeigen
    for (int row=0; row<FB_MAX_ROW; row++)
        clear_row(row);
    fb_redraw();
}

void pi4_init()
{
    pi4_uart_init();
    pi4_fb_init();
}



// Vorläufig eine RAM-Disk: Die Firmware lädt disk.img hierher
#define RAMDISK_BASE 0x08000000UL   // muss zu config.txt und Makefile passen
#define BLOCK_SIZE   512

static int pi4_read_block(int dev, uint32_t block, void *buf)
{
    if (dev != DEV_RAMDISK)
        return -1;              // Gerät gibt es nicht

    const uint8_t *src = (const uint8_t *)RAMDISK_BASE
                         + (uint64_t)block * BLOCK_SIZE;
    uint8_t *dst = buf;
    for (int i = 0; i < BLOCK_SIZE; i++)
        dst[i] = src[i];
    return 0;
}

static int pi4_write_block(int dev, uint32_t block, const void *buf)
{
    if (dev != DEV_RAMDISK)
        return -1;

    const uint8_t *src = buf;
    uint8_t *dst = (uint8_t *)RAMDISK_BASE + (uint64_t)block * BLOCK_SIZE;
    for (int i = 0; i < BLOCK_SIZE; i++)
        dst[i] = src[i];
    return 0;
}

const struct bios bios = {
    .conout = pi4_conout,
    .conin  = pi4_conin,
    .conready = pi4_conready,
    .init   = pi4_init,
    .read_block = pi4_read_block,
    .write_block = pi4_write_block
};
