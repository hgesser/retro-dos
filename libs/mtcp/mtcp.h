// Retro-DOS
// SPDX-License-Identifier: GPL-3.0-or-later
// mtcp.h: for programs that were written for mTCP, the TCP/IP of Michael B. Brutman
// for DOS. Names and meaning are the same as in its headers, but here the kernel
// does the work. Include this file instead of dos.h, tcp.h, dns.h, utils.h and so on

#pragma once
#include <stdint.h>
#include <stdio.h>

// ---- Compiler and PC ----

#define __interrupt
#define __far
#define far
#define near

typedef uint8_t  IpAddr_t[4];
typedef uint32_t clockTicks_t;

// Keys like from the PC BIOS. Ctrl-C calls the handler for Ctrl-Break, because there
// is no Ctrl-Break here. If the input is redirected there are never any keys
int      biosIsKeyReady(void);
unsigned biosKeyRead(void);

// ---- Time, 55 ms are one tick ----

#define TIMER_TICK_LEN           55ul
#define TIMER_MS_TO_TICKS(a)     ((a) / TIMER_TICK_LEN)
#define TIMER_SECS_TO_TICKS(a)   ((a) * 18ul)
#define Timer_diff(start, end)   ((clockTicks_t)((end) - (start)))
#define TIMER_GET_CURRENT()      Timer_now()
clockTicks_t Timer_now(void);

// ---- Names ----

class Dns {
  public:
    // 0 = found, 1 = asked, look again later, negative = error. We wait for the
    // answer, so it is never 1
    static int8_t resolve(const char *name, IpAddr_t ip, uint8_t sendReq);
    static uint8_t isQueryPending(void) { return 0; }
    static void drivePendingQuery(void) {}
};

// ---- TCP ----

#define MyMTU            1500
#define TCP_HEADERS      40             // sizeof(IpHeader) + sizeof(TcpHeader)
#define TCP_SOCKET_RING_SIZE 4
#define TCP_MAX_SOCKETS  8

#define TCP_SHUT_RD      0
#define TCP_SHUT_WR      1
#define TCP_SHUT_RDWR    2

// The program puts its data directly behind this
class TcpBuffer {
  public:
    static TcpBuffer *getXmitBuf(void);         // 0 = none free
    static void returnXmitBuf(TcpBuffer *b);
    uint16_t getDataLen(void)       { return size; }
    void     setDataLen(uint16_t n) { size = n; }
  private:
    uint16_t size;
};

class TcpSocket {
  public:
    IpAddr_t dstHost;                   // the other side
    uint16_t dstPort;

    int8_t  setRecvBuffer(uint16_t)     { return 0; }   // the kernel has one
    // Port 0 = any. These return 0 if it worked
    int8_t  connect(uint16_t srcPort, IpAddr_t host, uint16_t dstPort, uint32_t ms);
    int8_t  connectNonBlocking(uint16_t srcPort, IpAddr_t host, uint16_t dstPort);
    int8_t  isConnectComplete(void);
    int8_t  listen(uint16_t port, uint16_t recvBufferSize);
    int8_t  shutdown(uint8_t how);      // only TCP_SHUT_WR does something
    void    close(void);
    void    closeNonblocking(void)      { close(); }
    int8_t  isCloseDone(void)           { return 1; }

    int8_t  isClosed(void);             // there is no connection any more
    int8_t  isRemoteClosed(void);       // ... or the other side sends nothing more,
                                        // and we have fetched everything
    bool    recvDataWaiting(void);
    int16_t recv(uint8_t *buf, uint16_t size);  // 0 = nothing there, does not wait
    int16_t send(uint8_t *buf, uint16_t size);  // takes as much as fits, does not
                                                // wait
    int16_t enqueue(TcpBuffer *b);      // 0 = OK. The buffer is free afterwards

    struct {
        TcpSocket *socket;
        bool hasRoom(void)              { return socket->room() >= MyMTU; }
    } outgoing;

  private:
    friend class TcpSocketMgr;
    friend class Utils;
    int  number;                        // of the BDOS, -1 = none
    bool used, listening;
    uint32_t room(void);                // so many bytes can be sent at once
};

class TcpSocketMgr {
  public:
    static TcpSocket *getSocket(void);  // 0 = none free
    static int8_t freeSocket(TcpSocket *s);
    static TcpSocket *accept(void);     // next connection from others, 0 = none.
                                        // Does not wait
};

// Why did the last call fail? In the language of the user
const char *mtcp_error(void);

// ---- The rest ----

class Utils {
  public:
    static int8_t parseEnv(void)        { return 0; }
    static int8_t initStack(uint8_t sockets, uint8_t buffers,
                            void (*breakHandler)(), void (*ctrlCHandler)());
    static void   endStack(void);
    static void   processPackets(void) {}       // the kernel does it in every call
    static void   dumpStats(FILE *) {}
};
