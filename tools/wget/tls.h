// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// tls.h: encryption for a TCP connection, for https

#pragma once

// Agree on the keys with the server at the other end of the socket. check = make
// sure that it really is this host. All of them return a negative number after they
// have reported an error
int  tls_open(int socket, const char *host, int check);
int  tls_write(const void *data, unsigned size);
int  tls_read(void *data, unsigned room);       // number of bytes, 0 = end
void tls_close(void);
