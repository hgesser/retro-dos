// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// unix.h: how paths look for NetSurf, see unix.c

#pragma once

#define FILE_URL "file:///"

// Directory with the files of NetSurf, with a backslash at the end
void unix_set_resources(const char *path);

// "a:\dir\file" as an address "file:///A:/dir/file", 0 = no memory. A path without
// a drive counts from the current directory, and it has to be in CP437 then. The caller
// frees the result
char *unix_path_to_url(const char *path, const char *charset);

// Our messages are in CP437, NetSurf wants UTF-8. Valid until the next call
const char *unix_message(const char *text);

// For files from here, not for links in pages: is this a path of DOS with a drive?
int unix_is_dos_path(const char *s);
