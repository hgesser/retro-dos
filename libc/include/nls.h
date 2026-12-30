// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// nls.h: what else differs between languages. All of it comes from the same
// translations as the texts, see libintl.h
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <libintl.h>

// Date in the order of the language, buf needs room for 11 characters
char *nls_date(char *buf, int year, int month, int day);
// Put the three numbers of a date into the order year, month, day. first tells
// in which order they were typed: 'y' or 'd', 0 = that of the language
void  nls_date_order(int value[3], char first);
char  nls_thousands(void);          // separator between groups of digits
char  nls_decimal(void);            // decimal point

// Key pressed as the answer to a question: 'y' = yes, 'n' = no, 'a' = all,
// 's' = skip all, 0 = something else. The keys themselves depend on the language
char  nls_answer(int key);

// Environment of the program, see bdos.h. crt0.S sets it, getenv and gettext
// read it. COMMAND.COM lets it point to its own copy
extern const char *__environment;

#ifdef __cplusplus
}
#endif
