// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// localoptions.h: the parts of Dropbear that we use. The others are in
// ../src/default_options.h

#pragma once
#define DROPBEAR_CLIENT 1
#define DROPBEAR_SERVER 1

// These need other processes, or sockets that others can connect to
#define DROPBEAR_X11FWD 0
#define DROPBEAR_CLI_AGENTFWD 0
#define DROPBEAR_CLI_PROXYCMD 0
#define DROPBEAR_CLI_LOCALTCPFWD 0
#define DROPBEAR_CLI_REMOTETCPFWD 0
#define DROPBEAR_CLI_NETCAT 0
#define DROPBEAR_SVR_AGENTFWD 0
#define DROPBEAR_SVR_LOCALTCPFWD 0
#define DROPBEAR_SVR_REMOTETCPFWD 0
#define DROPBEAR_SVR_MULTIUSER 0
#define DROPBEAR_REEXEC 0
#define DROPBEAR_DELAY_HOSTKEY 0        // tools/sshd/main.c creates the key
#define DO_MOTD 0

// The same names and formats as OpenSSH, see keyfile.c
#define DROPBEAR_DEFAULT_CLI_AUTHKEY "~/.ssh/id_ed25519"
#define DROPBEAR_PATH_SSH_PROGRAM "ssh"     // scp starts it, see process.c
#define DROPBEAR_USE_PASSWORD_ENV 0     // others could read it with "set"
#define DROPBEAR_SMALL_CODE 0
#define DEBUG_TRACE 0

// The server only accepts keys. Whoever logs in can do everything, and a password can be
// guessed. It has only one visitor at a time, so nobody may block it for long
#define DROPBEAR_SVR_PASSWORD_AUTH 0
#define AUTH_TIMEOUT 60
