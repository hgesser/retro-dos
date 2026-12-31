// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sys/select.h: only so that NetSurf compiles, there is no select() here

#pragma once
#include <arpa/inet.h>

typedef struct { uint64_t bits; } fd_set;

#define FD_ZERO(set) ((set)->bits = 0)
