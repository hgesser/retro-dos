// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// pathdef.c: fixed paths and what ":version" says. Elsewhere the Makefile of Vim writes it

#include "vim.h"

char_u *default_vim_dir        = (char_u *)"a:\\dos\\vim";
char_u *default_vimruntime_dir = (char_u *)"a:\\dos\\vim";
char_u *all_cflags    = (char_u *)"aarch64-elf-gcc";
char_u *all_lflags    = (char_u *)"aarch64-elf-ld";
char_u *compiled_user = (char_u *)"";
char_u *compiled_sys  = (char_u *)"Retro-DOS";
