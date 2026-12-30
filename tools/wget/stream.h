// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// stream.h: connection to a server. The rest of the program does not know whether it
// is encrypted

#pragma once

#define DATA_TIMEOUT 30000              // milliseconds

// All of them return a negative number after they have reported an error.
// secure = with encryption
int stream_open(const char *host, unsigned port, int secure);
int stream_write(const void *data, unsigned size);
int stream_read(void *data, unsigned room);     // number of bytes, 0 = end
void stream_close(void);
void stream_no_check(void);             // accept every certificate from now on
int stream_error(int error);            // report an error of the BDOS, returns -1
