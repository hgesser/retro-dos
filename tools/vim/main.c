// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// main.c: the editor Vim. It is in libs/vim, main() too

// Scripts that call each other need more than the usual 128 KB of stack
unsigned _stklen = 0x200000;
