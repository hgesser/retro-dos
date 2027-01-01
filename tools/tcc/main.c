// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// main.c: the C compiler. It is TCC, its files are in libs/tinycc. tcc.c reads all of them
// with #include

#include "tcc.c"

#ifdef __RETRODOS__
// A large expression needs more than the usual 128 KB of stack, TCC is recursive
unsigned _stklen = 0x100000;

// Headers and libraries are beside tcc.com, wherever that is
const char *tcc_directory(void)
{
    static char path[260];
    char *s = tcc_basename(strcpy(path, __argv[0]));
    if (s > path) s[-1] = 0;
    else          strcpy(path, ".");
    return path;
}
#endif
