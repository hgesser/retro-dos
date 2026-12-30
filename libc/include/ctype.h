// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// ctype.h: only knows ASCII, no umlauts
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

int isalpha(int c);
int isdigit(int c);
int isalnum(int c);
int isxdigit(int c);
int isspace(int c);
int isblank(int c);
int isascii(int c);
int isupper(int c);
int islower(int c);
int iscntrl(int c);
int isprint(int c);
int isgraph(int c);
int ispunct(int c);
int toupper(int c);
int tolower(int c);

#ifdef __cplusplus
}
#endif
