# make

pdpmake 2.0.4 by Ron Yorston, commit `0faaf258c9b3eaa9f5e4f6842e2484cbea6f23f8`,
https://github.com/rmyorston/pdpmake, archive of the tag 2.0.4 with the SHA-256
`7e19294d54edf360591d76d3b7a0a511864902ac3a75a0b5b11c7b3cae14c13f`. It is in the public
domain, see `LICENSE`, and so are our changes and additions in this directory.

The program goes to `\dos\devel`, see [`devel`](../../devel/README.md) and `man make`.

`retrodos.c`, `retrodos.h`, `build.mk` and this file come from Retro-DOS. `retrodos.c` runs the
commands of a makefile:

- Programs are started directly, without COMMAND.COM. So the line can be longer than the 255
  characters that COMMAND.COM allows.
- `rm`, `cp`, `mv`, `mkdir`, `echo`, `cd` and `true` are built in, so that makefiles from Unix
  work without changes. `a && b` works, too.
- Everything else, such as `copy`, `>` and `|`, goes to `COMMAND.COM /c`.

Changes in the original files, all with `__RETRODOS__` or `IF_RETRODOS`:

- `rules.c`: rules and macros for TCC and programs with the ending `.com`, `EXE` is `.com`
- `make.c`, `modtime.c`: files have a resolution of two seconds, so the same time means up to
  date. What was built in this run counts as newer (`N_MADE`)
- `input.c`, `target.c`: paths with `\` and with a drive
- `main.c`: no signals, the macro `MAKE` keeps its value

Without `__RETRODOS__` the files still compile on macOS and Linux and pass the tests of pdpmake.
