// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// run.c: start a program, also one for MS-DOS

#include <process.h>
#include <string.h>
#include "internal.h"

#define EMULATOR "a:\\dos\\x86.com"

int64_t run_program(const char *path, const char *args, const char *env)
{
    char line[2 * PATH_SIZE + 4];
    char *s = line;

    int64_t error = bdos_call3(0x4B, (uint64_t)path, (uint64_t)args,
                               (uint64_t)env);
    if (error != ERR_FOREIGN) return error;

    // x86.com gets the full path in quotes, then the parameters
    *s++ = '"';
    if (bdos_call2(0x60, (uint64_t)path, (uint64_t)s) != 0) return error;
    s += strlen(s);
    *s++ = '"';
    *s++ = ' ';
    strncpy(s, args ? args : "", line + sizeof line - s - 1);
    line[sizeof line - 1] = 0;
    error = bdos_call3(0x4B, (uint64_t)EMULATOR, (uint64_t)line, (uint64_t)env);
    return error == ERR_NOT_FOUND || error == ERR_PATH ? ERR_FOREIGN : error;
}
