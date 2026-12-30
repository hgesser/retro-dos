// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// libintl.h: messages in other languages, a small version of GNU gettext. The
// source code contains the English text, a:\dos\de.mo the German one. It is
// used after "set LANG=de". If anything is missing, the text stays English
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

char *gettext(const char *text);

// Mark texts for xgettext: _() also translates them, N_() is for tables whose
// entries go through gettext later
#define _(text)  gettext(text)
#define N_(text) text

#ifdef __cplusplus
}
#endif
