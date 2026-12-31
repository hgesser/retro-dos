// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// config.h: what configure would find out about the system

#pragma once
#define BUNDLED_LIBTOM 1
#define DISABLE_ZLIB 1
#define DISABLE_SYSLOG 1
#define DISABLE_PAM 1
#define DISABLE_LASTLOG 1
#define DISABLE_UTMP 1
#define DISABLE_UTMPX 1
#define DISABLE_WTMP 1
#define DISABLE_WTMPX 1
#define DISABLE_PUTUTLINE 1
#define DISABLE_PUTUTXLINE 1
#define DROPBEAR_FUZZ 0

#define HAVE_CLOCK_GETTIME 1
#define HAVE_CONST_GAI_STRERROR_PROTO 1
#define HAVE_DAEMON 1
#define HAVE_FREEADDRINFO 1
#define HAVE_GAI_STRERROR 1
#define HAVE_GETADDRINFO 1
#define HAVE_GETNAMEINFO 1
#define HAVE_GETUSERSHELL 1        // nobody asks for it
#define HAVE_GETRANDOM 1
#define HAVE_INTTYPES_H 1
#define HAVE_NETINET_IN_H 1
#define HAVE_NETINET_TCP_H 1
#define HAVE_STRUCT_ADDRINFO 1
#define HAVE_STRUCT_IN6_ADDR 1
#define HAVE_STRUCT_SOCKADDR_IN6 1
#define HAVE_STRUCT_SOCKADDR_STORAGE 1
#define HAVE_STRUCT_SOCKADDR_STORAGE_SS_FAMILY 1
#define HAVE_SYS_UIO_H 1
#define HAVE_UINT8_T 1
#define HAVE_UINT16_T 1
#define HAVE_UINT32_T 1
#ifndef DBMULTI_scp
#define HAVE_FORK 1                 // there is one, but it fails
#endif                              // without it, scp uses vfork()
