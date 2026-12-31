// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// qemuusb.h: USB devices of "make run": network adapter, keyboard and mouse

#pragma once
#include <stdint.h>

// base = address of the USB controller (Synopsys DesignWare 2). Only call this in QEMU,
// because it resets the controller. 1 = there is one with something connected to it
int  qemuusb_open(uintptr_t base);
void qemuusb_poll(void);        // fetch what keyboard and mouse have to say

// ---- For qemunet.c ----

#define PIECE       64              // largest packet on USB
#define KIND_DATA0  0u
#define KIND_DATA1  2u
#define SET_IN      (1u << 15)
#define SET_BULK    (2u << 18)

// Which device, and which of its pipes
#define TO(device, pipe) ((uint32_t)(device) << 22 | (uint32_t)(pipe) << 11)

// Transfer one piece on channel 0. Returns the number of bytes, or -1. The next piece
// then needs the other kind
int  qemuusb_transfer(uint32_t settings, uint32_t kind, volatile void *data,
                      uint32_t size);
// Request to the device itself, at most one piece. The answer is in qemuusb_answer
int  qemuusb_request(int device, uint8_t type, uint8_t number, uint16_t value,
                     uint16_t index, uint16_t size);
extern uint8_t qemuusb_answer[PIECE];
// Transfer without waiting, every user has a channel of its own. The result is 0 =
// not finished, -1 = the device has nothing, start again, otherwise bytes + 1
void qemuusb_start(int channel, uint32_t settings, uint32_t kind, volatile void *data,
                   uint32_t size);
int  qemuusb_result(int channel, uint32_t size);
