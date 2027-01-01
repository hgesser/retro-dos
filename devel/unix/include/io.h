// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// io.h: only for macOS and Linux, where these functions are in other headers

#pragma once
#include <fcntl.h>
#include <unistd.h>
#ifndef O_BINARY
#define O_BINARY 0
#endif
