// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// mailbox.h: questions and requests to the firmware. All Pi models use the same
// messages ("tags"), only the address of the mailbox differs

#pragma once
#include <stdint.h>

// The message, the graphics processor writes its answers here, too:
//   0 = size in bytes, 1 = 0, from 2 on the tags, 0 at the end
#define MBOX_WORDS 36
extern volatile uint32_t mbox[MBOX_WORDS];

// base = address of the registers. memory = where the graphics processor sees
// the start of our memory
void mbox_init(uintptr_t base, uint32_t memory);

int mbox_call(void);            // send mbox, 1 = successful
// Tag with two values, returns the second one of the answer. The first one is in
// mbox[5]
uint32_t mbox_tag(uint32_t tag, uint32_t a, uint32_t b);

// Some tags
#define TAG_BOARD_REVISION 0x00010002   // first value of the answer
#define TAG_MAC_ADDRESS    0x00010003   // six bytes from mbox[5] on
#define TAG_ARM_MEMORY     0x00010005   // start and size
#define TAG_CLOCK_RATE     0x00030002   // clock, the answer is in Hz
#define TAG_CLOCK_MAX      0x00030004
#define TAG_CLOCK_MEASURED 0x00030047
#define TAG_TEMPERATURE    0x00030006   // sensor 0, in thousandths of a degree Celsius
#define TAG_SET_CLOCK      0x00038002   // clock, Hz, 1 = leave the voltage as it is

// Screen. All of these in one message, the answers may differ from the request
#define TAG_DISPLAYS       0x00040013   // number of monitors
#define TAG_SCREEN_SIZE    0x00040003   // width and height
#define TAG_SET_SCREEN     0x00048003
#define TAG_SET_BUFFER     0x00048004   // width and height in memory
#define TAG_SET_DEPTH      0x00048005   // bits per pixel
#define TAG_SET_ORDER      0x00048006   // 0 = blue in the lowest bits, 1 = red
#define TAG_SET_ALPHA      0x00048007   // 2 = pixels are never transparent
#define TAG_SET_OFFSET     0x00048009
#define TAG_FRAMEBUFFER    0x00040001   // create it: address and size
#define TAG_PITCH          0x00040008   // bytes per line

// Some clocks
#define CLOCK_UART 2
#define CLOCK_ARM  3

void mbox_test(void);           // for debugging: ask for the board revision
