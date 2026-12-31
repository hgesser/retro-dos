// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// names.h: names of files that come from another computer. There they are in UTF-8 and
// have a /: /d:/dir/file is d:\dir\file, and / has all drives

#pragma once
#include <stddef.h>

// macOS writes many letters as two characters, first the letter and then what is above
// it. Put them together. Returns the size. The result is never longer, to can be from
size_t name_compose(char *to, const char *from);

enum { NAME_BAD = -1, NAME_ROOT, NAME_OK };         // NAME_ROOT = all drives

// The full path as DOS writes it, dos has room for PATH_SIZE bytes. Relative ones start
// in HOME, without it in the current directory
#define NAME_PATTERN 1                  // how: the last part can have * and ?
#define NAME_DRIVE   2                  // how: /a:/dir/d:/file is /d:/file
int name_to_dos(char *dos, const char *name, int how);

// And back, name has room for NAME_SIZE bytes. A path gets the form /d:/dir/file
#define NAME_SIZE 1024
void name_from_dos(char *name, const char *dos);
void name_utf8(char *to, size_t size, const char *text);        // any text in CP437
