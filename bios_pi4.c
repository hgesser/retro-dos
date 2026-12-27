// Retro-DOS
// bios_pi4.c

#include <stdint.h>
#include "bios.h"

#define UART_BASE 0xFE201000UL
#define UART_DR   (*(volatile uint32_t *)(UART_BASE + 0x00))
#define UART_FR   (*(volatile uint32_t *)(UART_BASE + 0x18))


static void pi4_conout(char c)
{
    while (UART_FR & (1 << 5))
        ;                       // Sendepuffer voll: warten
    UART_DR = (uint8_t)c;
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


