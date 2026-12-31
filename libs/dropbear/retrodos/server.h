// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// server.h: the server of Dropbear for one visitor

#pragma once

// tcp = connection from function 118h, key_file = private key of the server. Ends the
// program when the visitor has gone
[[noreturn]] void server_run(int tcp, const char *key_file);
