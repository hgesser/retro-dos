// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// localoptions.h: the parts of Dropbear that we use. The others are in
// ../src/default_options.h

#pragma once
#define DROPBEAR_CLIENT 1
#define DROPBEAR_SERVER 0

// These need other processes, or sockets that others can connect to
#define DROPBEAR_X11FWD 0
#define DROPBEAR_CLI_AGENTFWD 0
#define DROPBEAR_CLI_PROXYCMD 0
#define DROPBEAR_CLI_LOCALTCPFWD 0
#define DROPBEAR_CLI_REMOTETCPFWD 0
#define DROPBEAR_CLI_NETCAT 0

#define DROPBEAR_CLI_PUBKEY_AUTH 0      // not yet
#define DROPBEAR_USE_PASSWORD_ENV 0     // others could read it with "set"
#define DROPBEAR_SMALL_CODE 0
#define DEBUG_TRACE 0
#define DROPBEAR_SVR_PASSWORD_AUTH 0    // needs crypt()
