// Retro-DOS
// bios_pi4.c

#include <stdint.h>
#include "bios.h"

#define UART_BASE 0xFE201000UL
#define UART_DR   (*(volatile uint32_t *)(UART_BASE + 0x00))
#define UART_FR   (*(volatile uint32_t *)(UART_BASE + 0x18))

#define MBOX_BASE   0xFE00B880UL
#define MBOX_R_DATA (*(volatile uint32_t *)(MBOX_BASE + 0x00))
#define MBOX_R_STAT (*(volatile uint32_t *)(MBOX_BASE + 0x18))
#define MBOX_W_DATA (*(volatile uint32_t *)(MBOX_BASE + 0x20))
#define MBOX_W_STAT (*(volatile uint32_t *)(MBOX_BASE + 0x38))


static volatile uint32_t mbox[36] __attribute__((aligned(16)));

/*
 static const uint8_t glyph_A[16] = {
    0x00, 0x00, 0x10, 0x38, 0x6C, 0xC6, 0xC6, 0xFE,
    0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00,
};
static const uint8_t glyph_L[16] = {
    0x00, 0x00, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0,
    0xC0, 0xC0, 0xC0, 0xFE, 0x00, 0x00, 0x00, 0x00,
};
*/

static const uint8_t font[256 * 16] = {
#embed "fonts/spleen-8x16-cp437.raw"
};

static volatile uint32_t *fb;
static uint32_t fb_stride;      // Pixel pro Zeile




// FUNCTIONS

static void pi4_conout(char c)
{
    while (UART_FR & (1 << 5))
        ;                       // Sendepuffer voll: warten
    UART_DR = (uint8_t)c;
}

static void print_hex(uint32_t v)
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


const struct bios bios = {
    .conout = pi4_conout,
    .conin  = pi4_conin,
};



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
    const uint8_t *glyph = (uint8_t *)(font + (uint8_t)c * 16);
    fb_glyph(x, y, glyph, fg, bg);
    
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
    
    
    // Framebuffer dunkelblau füllen
    for (int y = 0; y<480; y++)
        for (int x = 0; x<640; x++) {
            fb[x+fb_stride*y] = 0x000000AA;  // dunkelblau
            //if ((x==1) || (x==638) || (y==1) || (y==478))
            //    fb[x+fb_stride*y] = 0x00FFFFFF;  // weißer Rahmen
        }
    
    // fb_glyph(100, 100, glyph_A, 0x00FFFFFF, 0x000000AA);
    // fb_glyph(108, 100, glyph_L, 0x00FFFFFF, 0x000000AA);

    //fb_char(100, 100, 'A', 0x00FFFFFF, 0x000000AA);
    //fb_char(108, 100, 'L', 0x00FFFFFF, 0x000000AA);
    for (uint8_t i=0; i<16; i++)
        for (uint8_t j=0; j<16; j++) {
            char c = (char)(j*16+i);
            fb_char(i*8, j*16, c, 0x00FFFFFF, 0x000000AA);
        }
}
