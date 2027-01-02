/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   Turn the order of the bytes */
#pragma once
#define bswap_16 __builtin_bswap16
#define bswap_32 __builtin_bswap32
#define bswap_64 __builtin_bswap64
