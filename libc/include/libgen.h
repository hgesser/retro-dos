// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// libgen.h: parts of a path. Both / and \ separate, a drive stays with the directory

#pragma once
#ifdef __cplusplus
extern "C" {
#endif
// They can change path, and the result can be a part of it
char *basename(char *path);
char *dirname(char *path);

#ifdef __cplusplus
}
#endif
