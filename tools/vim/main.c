// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// main.c: the editor Vim. It is in libs/vim, main() too

// Searching with complicated patterns needs more than the usual 128 KB of stack
unsigned _stklen = 0x40000;
