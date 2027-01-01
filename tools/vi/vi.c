// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// vi.c: another name for Vim. Starts vim.com from its own directory with the same parameters

#include <string.h>
#include "util.h"

uint64_t dos_main(const char *args, const char *env)
{
    // The path of this program follows the environment
    while (*env) env += strlen(env) + 1;
    char path[PATH_SIZE + 8];
    strcpy(path, env + 3);
    char *name = strrchr(path, '\\');
    strcpy(name ? name + 1 : path, "vim.com");

    if (bdos_call3(0x4B, (uint64_t)path, (uint64_t)(args ? args : ""), 0) != 0) {
        message("vi: there is no vim.com beside this program");
        return 1;
    }
    return bdos_call(0x4D, 0);              // its exit code
}
