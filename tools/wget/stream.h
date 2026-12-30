// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// stream.h: connection to a server. The rest of the program does not know that it is
// TCP, so that encryption can come in between later

#pragma once

// All of them return a negative number after they have reported an error
int stream_open(const char *host, unsigned port);
int stream_write(const void *data, unsigned size);
int stream_read(void *data, unsigned room);     // number of bytes, 0 = end
void stream_close(void);
