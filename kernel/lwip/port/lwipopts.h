// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// lwipopts.h: which parts of lwIP we use. Everything else has its default from
// lwip/opt.h

#pragma once

// There are no threads. lwIP only works while net_poll() calls it
#define NO_SYS              1
#define SYS_LIGHTWEIGHT_PROT 0
#define LWIP_NETCONN        0
#define LWIP_SOCKET         0

#define LWIP_IPV4           1
#define LWIP_IPV6           0
#define LWIP_ICMP           1
#define LWIP_RAW            1       // for ping
#define LWIP_UDP            1       // for DHCP and programs
#define LWIP_TCP            1
#define LWIP_DHCP           1
#define LWIP_DNS            1       // only keeps the server that DHCP tells us
// Do not check for several seconds whether someone else uses the new address
#define LWIP_DHCP_DOES_ACD_CHECK 0
#define LWIP_ACD            0

#define LWIP_NETIF_HOSTNAME 1
#define LWIP_NETIF_STATUS_CALLBACK 1
// Packets to ourselves, also to 127.0.0.1
#define LWIP_HAVE_LOOPIF    1
#define LWIP_NETIF_LOOPBACK 1

// Memory
#define MEM_ALIGNMENT       8
#define MEM_SIZE            (1024 * 1024)
#define PBUF_POOL_SIZE      1024    // more than 16 connections may use, see TCP_WND
#define PBUF_POOL_BUFSIZE   1536    // a whole packet fits into one buffer
#define IP_REASS_MAX_PBUFS  20      // waiting for the rest of a large packet
#define MEMP_NUM_PBUF       256
#define MEMP_NUM_UDP_PCB    12      // 8 for programs, see net.c
#define ARP_TABLE_SIZE      32
// While we ask for the address of a device, keep all parts of a large packet.
// Otherwise only the last one would be left
#define ARP_QUEUEING        1
#define ARP_QUEUE_LEN       8
#define ETH_PAD_SIZE        2       // then IP headers are at even addresses

// TCP
#define TCP_MSS             1460
// So many bytes may be on the way to us without waiting for an answer. More is not
// possible without another extension of the protocol, and it has to fit into the pool
#define TCP_WND             (44 * TCP_MSS)
#define TCP_SND_BUF         (16 * TCP_MSS)
#define TCP_SND_QUEUELEN    64
#define MEMP_NUM_TCP_SEG    1024
#define MEMP_NUM_TCP_PCB    32      // 16 for programs, others are still closing
// A server can start again at once, although old connections to its port are not
// quite over yet
#define SO_REUSE            1
#define LWIP_TCP_SACK_OUT   1       // tell which parts are missing
#define LWIP_RANDOMIZE_INITIAL_LOCAL_PORTS 1

#define LWIP_STATS          0
