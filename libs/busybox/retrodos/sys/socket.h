/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   libbb.h declares functions for the network with these. Nothing here uses it */
#pragma once
#define AF_UNSPEC 0
#define AF_UNIX   1
#define AF_INET   2
#define AF_INET6  10
#define SOCK_STREAM    1
#define SOCK_DGRAM     2
#define SOCK_RAW       3
#define SOCK_RDM       4
#define SOCK_SEQPACKET 5
struct sockaddr { unsigned short sa_family; char sa_data[14]; };
int socket(int, int, int);
int bind(int, const struct sockaddr *, int);
int listen(int, int);
long sendto(int, const void *, unsigned long, int, const struct sockaddr *, int);
