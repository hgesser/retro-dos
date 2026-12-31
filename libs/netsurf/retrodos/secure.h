// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// secure.h: encryption for https, several connections at the same time. No function waits

#pragma once
#include <stdbool.h>
#include <stddef.h>

struct cert_chain;
struct secure;

// Results besides the errors of the BDOS
#define SECURE_WAIT        -1000    // nothing possible at the moment, try again later
#define SECURE_CERTIFICATE -1001    // this may be somebody else, see secure_chain
#define SECURE_REFUSED     -1002    // the two sides cannot agree
#define SECURE_NO_RANDOM   -1003
#define SECURE_NO_FILE     -1004    // no certificates in \dos\etc\ssl
#define SECURE_DAMAGED     -1005
#define SECURE_MEMORY      -1006

// For the TCP connection socket to this host. check = make sure that it really is this
// host, old = not TLS 1.3. Returns 0 and sets result if that fails
struct secure *secure_open(int socket, const char *host, bool check, bool old, int *result);
int  secure_handshake(struct secure *s);                        // 0 = finished
int  secure_write(struct secure *s, const void *data, size_t size); // number of bytes
int  secure_read(struct secure *s, void *data, size_t room);    // the same, 0 = end
void secure_close(struct secure *s);
void secure_quit(void);             // frees what all of them have in common

// The certificates that the server has shown, and what is wrong with them
const struct cert_chain *secure_chain(const struct secure *s);
const char *secure_message(int result);                         // 0 = not one of ours
