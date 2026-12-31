// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// keyfile.h: files with keys, for ssh-keygen and sshd

#pragma once
#include "signkey.h"

char *dos_name(const char *file);       // as DOS writes it, valid until the end
void  make_directory(const char *file); // for this file. An error shows when it is written
void  show_fingerprint(const unsigned char *data, unsigned size, const char *name);
void  show_key(sign_key *key);          // print its fingerprint
