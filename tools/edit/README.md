# EDIT

This is FreeDOS EDIT 0.9c, adapted for Retro-DOS. It is based on the window
library D-Flat (DFlat+). The authors are listed in `contrib.txt`.

Source: https://github.com/boeckmann/edit, commit 88b8960 of June 2, 2025.

**License:** GNU General Public License, version 2, see `COPYING`. It covers
everything in this directory, including the changes and `retrodos.c`.

## Changes for Retro-DOS (December 2026)

Changed files have a note at the beginning, most changes are inside
`#ifdef __RETRODOS__`.

- `retrodos.c` replaces `console.c`, `mouse.c` and `portab.c`, which talked
  directly to the BIOS and the video memory of the PC. Now screen and keyboard
  use `screen.h` and `keyboard.h` from the C library.
- The screen has 80 x 30 characters.
- Paths and file names may be long.
- Files may have 300,000 instead of 64,000 bytes.
- The help file is read with fixed number sizes, because `int` used to have
  16 bits.
- An access before the start of the text in `editbox.c` is fixed.
- Accesses through empty pointers are fixed in `edit.c`, `msgbox.c` and `popdown.c`,
  and one before the start of a table in `search.c`. In DOS they went unnoticed, but
  on the Raspberry Pi 5 and 500 nothing is at address 0, so the program ended there.
- There is no mouse, no sound and no switching of the number of lines.

## Files

- `build.mk`: rules for `make`, in addition to those in the Makefile
- `help/edit.txt`: text of the help. When building on the Mac, `huffc` and
  `fixhelp` turn it into `edit.hlp`
