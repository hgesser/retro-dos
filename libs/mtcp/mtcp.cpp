// Retro-DOS
// SPDX-License-Identifier: GPL-3.0-or-later
// mtcp.cpp: the interface of mTCP on top of the BDOS, see mtcp.h

#include <io.h>
#include <keyboard.h>
#include <libintl.h>
#include <netname.h>
#include <string.h>
#include "bdos.h"
#include "mtcp.h"

#define SEND_TIMEOUT 10000              // milliseconds
#define BUFFERS      20
#define BUFFER_SIZE  2048

static int last_error;
static void (*break_handler)();

const char *mtcp_error(void)
{
    switch (last_error) {
        case ERR_NO_ANSWER: return _("the server does not answer");
        case ERR_REFUSED:   return _("the server refuses the connection");
        case ERR_BROKEN:    return _("the connection was interrupted");
        case ERR_BREAK:     return "^C";
        case ERR_ACCESS:    return "the port is already in use";
        default:            return net_message(last_error);
    }
}

// ---- Keys and time ----

int biosIsKeyReady(void)
{
    int ready = 0, stop = key_break();
    if (!stop && isatty(HANDLE_IN)) {
        ready = key_ready();
        stop = key_break();             // it may have come in just now
    }
    if (stop && break_handler) break_handler();
    return ready && !stop;
}

unsigned biosKeyRead(void)
{
    return key_read();
}

clockTicks_t Timer_now(void)
{
    return net_micros() / (TIMER_TICK_LEN * 1000);
}

// ---- Names ----

int8_t Dns::resolve(const char *name, IpAddr_t ip, uint8_t)
{
    uint8_t found[1][4];
    int n = net_lookup(name, found, 1, 0);
    if (n <= 0) {
        last_error = n;
        return -1;
    }
    memcpy(ip, found[0], 4);
    return 0;
}

// ---- Buffers ----

static struct {
    alignas(8) uint8_t data[BUFFER_SIZE];
    bool used;
} buffers[BUFFERS];

TcpBuffer *TcpBuffer::getXmitBuf(void)
{
    for (auto &b : buffers) {
        if (b.used) continue;
        b.used = true;
        return (TcpBuffer *)b.data;
    }
    return 0;
}

void TcpBuffer::returnXmitBuf(TcpBuffer *buffer)
{
    for (auto &b : buffers)
        if ((TcpBuffer *)b.data == buffer) b.used = false;
}

// ---- Connections ----

static TcpSocket sockets[TCP_MAX_SOCKETS];

static int8_t failed(int error)
{
    last_error = error;
    return -1;
}

static bool get_info(int number, struct tcp_info *info)
{
    memset(info, 0, sizeof *info);
    info->socket = number;
    return number >= 0 && bdos_call(0x119, (uint64_t)info) == 0;
}

int8_t TcpSocket::connectNonBlocking(uint16_t srcPort, IpAddr_t host, uint16_t port)
{
    struct tcp_connect to = {};
    memcpy(to.ip, host, 4);
    memcpy(dstHost, host, 4);
    to.port = dstPort = port;
    to.our_port = srcPort;
    number = (int)bdos_call(0x112, (uint64_t)&to);
    return number < 0 ? failed(number) : 0;
}

// Asks for Ctrl-C itself, the kernel would not stop waiting because of it
int8_t TcpSocket::connect(uint16_t srcPort, IpAddr_t host, uint16_t port, uint32_t ms)
{
    if (connectNonBlocking(srcPort, host, port) != 0) return -1;
    uint64_t start = net_micros();
    struct tcp_info info;
    int error = 0;
    while (!error) {
        if (!get_info(number, &info)) error = ERR_HANDLE;
        else if (info.error)          error = info.error;
        else if (info.connected)      return 0;
        else if (key_break())         error = ERR_BREAK;
        else if (net_micros() - start > ms * 1000ull) error = ERR_NO_ANSWER;
    }
    close();
    return failed(error);
}

int8_t TcpSocket::isConnectComplete(void)
{
    struct tcp_info info;
    return get_info(number, &info) && info.connected && !info.error;
}

int8_t TcpSocket::listen(uint16_t port, uint16_t)
{
    number = (int)bdos_call(0x117, port);
    listening = number >= 0;
    return listening ? 0 : failed(number);
}

int8_t TcpSocket::shutdown(uint8_t how)
{
    if (how == TCP_SHUT_RD) return 0;
    int error = (int)bdos_call(0x11A, number);
    return error ? failed(error) : 0;
}

void TcpSocket::close(void)
{
    if (number >= 0) bdos_call(0x115, number);
    number = -1;
    listening = false;
}

int8_t TcpSocket::isClosed(void)
{
    struct tcp_info info;
    return !get_info(number, &info) || info.error;
}

int8_t TcpSocket::isRemoteClosed(void)
{
    struct tcp_info info;
    if (!get_info(number, &info)) return 1;
    return info.received == 0 && (info.finished || info.error);
}

bool TcpSocket::recvDataWaiting(void)
{
    struct tcp_info info;
    return get_info(number, &info) && info.received > 0;
}

int16_t TcpSocket::recv(uint8_t *buf, uint16_t size, uint32_t ms)
{
    struct tcp_data d = {};
    d.socket = number;
    d.size   = size > INT16_MAX ? INT16_MAX : size;
    d.data   = buf;
    d.timeout = ms;
    int error = (int)bdos_call(0x114, (uint64_t)&d);
    if (error == ERR_NO_ANSWER) return 0;
    if (!error && d.size > 0) lastActivity = Timer_now();
    return error ? failed(error) : (int16_t)d.size;
}

void TcpSocket::flushRecv(void)
{
    static uint8_t nowhere[4096];
    while (recvDataWaiting() && recv(nowhere, sizeof nowhere) > 0) {}
}

uint32_t TcpSocket::room(void)
{
    struct tcp_info info;
    return get_info(number, &info) ? info.room : 0;
}

static int send_all(int number, const void *data, uint32_t size)
{
    struct tcp_data d = {};
    d.socket  = number;
    d.size    = size;
    d.timeout = SEND_TIMEOUT;
    d.data    = (void *)data;
    return (int)bdos_call(0x113, (uint64_t)&d);
}

int16_t TcpSocket::send(uint8_t *buf, uint16_t size)
{
    if (isClosed()) return failed(ERR_BROKEN);
    uint32_t n = room();
    if (n > size) n = size;
    if (n > INT16_MAX) n = INT16_MAX;
    int error = n ? send_all(number, buf, n) : 0;
    if (n && !error) lastActivity = Timer_now();
    return error ? failed(error) : (int16_t)n;
}

int16_t TcpSocket::enqueue(TcpBuffer *b)
{
    int error = send_all(number, b + 1, b->getDataLen());
    TcpBuffer::returnXmitBuf(b);
    return error ? failed(error) : 0;
}

TcpSocket *TcpSocketMgr::getSocket(void)
{
    for (auto &s : sockets) {
        if (s.used) continue;
        s = {};
        s.used = true;
        s.number = -1;
        s.outgoing.socket = &s;
        return &s;
    }
    return 0;
}

int8_t TcpSocketMgr::freeSocket(TcpSocket *s)
{
    s->close();
    s->used = false;
    return 0;
}

TcpSocket *TcpSocketMgr::pending;

TcpSocket *TcpSocketMgr::take(uint32_t ms)
{
    for (auto &from : sockets) {
        if (!from.used || !from.listening) continue;
        TcpSocket *s = getSocket();
        if (!s) return 0;
        struct tcp_accept a = {};
        a.socket  = from.number;
        a.timeout = ms;
        s->number = (int)bdos_call(0x118, (uint64_t)&a);
        s->lastActivity = Timer_now();
        struct tcp_info info;
        if (get_info(s->number, &info)) {
            memcpy(s->dstHost, info.ip, 4);
            s->dstPort = info.port;
            return s;
        }
        freeSocket(s);
    }
    return 0;
}

TcpSocket *TcpSocketMgr::accept(void)
{
    TcpSocket *s = pending;
    pending = 0;
    return s ? s : take(0);
}

uint16_t TcpSocketMgr::getSocketsPendingAccept(void)
{
    if (!pending) pending = take(0);
    return pending != 0;
}

void TcpSocketMgr::waitForConnection(uint32_t ms)
{
    if (!pending) pending = take(ms);
}

// ---- The rest ----

int8_t Utils::initStack(uint8_t, uint8_t, void (*handler)(), void (*)())
{
    key_break();                        // from now on Ctrl-C does not end us
    break_handler = handler;
    return 0;
}

void Utils::endStack(void)
{
    for (auto &s : sockets)
        if (s.used) TcpSocketMgr::freeSocket(&s);
}
