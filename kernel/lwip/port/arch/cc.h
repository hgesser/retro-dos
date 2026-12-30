// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// cc.h: what lwIP has to know about compiler and kernel

#pragma once
#include <stdint.h>

// These headers do not exist in the kernel
#define LWIP_NO_INTTYPES_H 1
#define LWIP_NO_UNISTD_H   1
#define LWIP_NO_CTYPE_H    1

#define X8_F  "x"
#define U16_F "u"
#define S16_F "d"
#define X16_F "x"
#define U32_F "u"
#define S32_F "d"
#define X32_F "x"
#define SZT_F "lu"

void lwip_problem(const char *message);     // port.c
#define LWIP_PLATFORM_DIAG(x)
#define LWIP_PLATFORM_ASSERT(message) lwip_problem(message)

uint32_t lwip_random(void);
#define LWIP_RAND() lwip_random()
