// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// net.h: TCP/IP. Only net.c knows lwIP

#pragma once
#include <stdint.h>
#include "devices.h"

void net_init(void);                // after bios.find_devices()
// Fetch packets, answer them, and whatever else is due. There are no interrupts
// for this, so call it often. It does not wait
void net_poll(void);
// Add the addresses of adapter n. Its other fields come from the BIOS
void net_addresses(uint32_t n, struct net_info *info);
// These are the BDOS functions 10Bh to 11Ch, see devices.h. Some of them wait, and
// Ctrl-C can end the program meanwhile
int  net_arp_entry(uint32_t n, struct arp_entry *entry);
int  net_arp(struct arp_entry *entry);
int  net_ping(struct ping *ping);
int  net_udp_open(uint32_t port);
int  net_udp_send(const struct udp_packet *packet);
int  net_udp_receive(struct udp_packet *packet);
int  net_udp_close(int socket);
int  net_tcp_connect(const struct tcp_connect *to);
int  net_tcp_send(const struct tcp_data *data);
int  net_tcp_receive(struct tcp_data *data);
int  net_tcp_close(int socket);
int  net_tcp_listen(uint32_t port);
int  net_tcp_accept(const struct tcp_accept *from);
int  net_tcp_info(struct tcp_info *info);
int  net_tcp_finish(int socket);
int  net_capture_start(uint32_t keep);
int  net_capture_next(struct net_capture *packet);

// For service.c. The kernel listens, until the program of the service does
#define SERVICE_PATIENCE 10         // seconds, so long somebody waits for a program
int  net_service_open(uint32_t port);       // socket or ERR_...
void net_service_close(int socket);
int  net_service_next(struct tcp_info *visitor);    // who has waited longest? His
                                            // service, -1 = nobody
int  net_service_served(int socket);        // has the last program taken anybody?
void net_service_refuse(int socket);        // all that are waiting
void net_service_visitors(int socket, struct service_info *info);

void net_close_all(unsigned owner);         // owner = level of the program
