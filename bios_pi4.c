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


static volatile uint32_t mbox[36] __attribute__((aligned(16)));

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
