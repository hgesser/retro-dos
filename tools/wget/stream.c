// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// stream.c: connection to a server

#include <libintl.h>
#include <netname.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"
#include "stream.h"
#include "tls.h"

#define ADDRESSES       8               // try so many of one server
#define CONNECT_TIMEOUT 10000           // milliseconds

static int tcp = -1;                    // socket
static int encrypted;                   // with TLS
static int check = 1;                   // the certificate

int stream_error(int error)
{
    const char *text;
    switch (error) {
        case ERR_NO_ANSWER: text = _("the server does not answer");         break;
        case ERR_REFUSED:   text = _("the server refuses the connection");  break;
        case ERR_BROKEN:    text = _("the connection was interrupted");     break;
        default:            text = net_message(error);
    }
    fprintf(stderr, "wget: %s\n", text);
    return -1;
}

void stream_no_check(void)
{
    check = 0;
}

int stream_open(const char *host, unsigned port, int secure)
{
    uint8_t ip[ADDRESSES][4];
    int n = net_lookup(host, ip, ADDRESSES, 0);
    if (n < 0) {
        fprintf(stderr, "wget: %s: %s\n", host, net_message(n));
        return -1;
    }
    for (int i = 0; i < n; i++) {
        struct tcp_connect to = { .port = port, .timeout = CONNECT_TIMEOUT };
        memcpy(to.ip, ip[i], 4);
        tcp = (int)bdos_call(0x112, (uint64_t)&to);
        if (tcp >= 0) {
            encrypted = secure;
            return secure ? tls_open(tcp, host, check) : 0;
        }
    }
    return stream_error(tcp);
}

int stream_write(const void *data, unsigned size)
{
    if (encrypted) return tls_write(data, size);
    struct tcp_data d = { .socket = tcp, .size = size, .timeout = DATA_TIMEOUT,
                          .data = (void *)data };
    int r = (int)bdos_call(0x113, (uint64_t)&d);
    return r == 0 ? 0 : stream_error(r);
}

int stream_read(void *data, unsigned room)
{
    if (encrypted) return tls_read(data, room);
    struct tcp_data d = { .socket = tcp, .size = room, .timeout = DATA_TIMEOUT,
                          .data = data };
    int r = (int)bdos_call(0x114, (uint64_t)&d);
    return r == 0 ? (int)d.size : stream_error(r);
}

void stream_close(void)
{
    if (tcp < 0) return;
    if (encrypted) tls_close();
    bdos_call(0x115, tcp);
    tcp = -1;
}
