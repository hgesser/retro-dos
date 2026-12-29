# Libraries

`pack` belongs to Retro-DOS: a common interface for the three compressors
(`pack.h`), plus file names (`names.h`), the structure of ZIP files (`zip.h`) and
the main program of `gzip`, `bzip2` and `xz`.

The rest comes from others, fetched on December 29, 2026:

| Directory | Source | License |
|---|---|---|
| `zlib` | zlib 1.4, https://zlib.net | zlib license, see `zlib/LICENSE` |
| `bzip2` | bzip2 1.0.8, https://sourceware.org/bzip2/ | BSD-style, see `bzip2/LICENSE` |
| `xz` | liblzma from XZ Utils 5.8.5, https://tukaani.org/xz/ | 0BSD, see `xz/COPYING.0BSD` |
| `magic` | file and libmagic 5.48, https://astron.com/pub/file/ | 2-clause BSD, see `magic/COPYING` |

Except for one line these files are unchanged, only files that are not needed
are missing. `zlib/gzguts.h`, `xz/config.h` and `xz/signal.h` come from Retro-DOS.

## magic

- The line for `PATHSEP` in `file.h` is changed: several files with rules are
  separated by a semicolon here, because the colon belongs to the drive.
- `magic.h` is `magic.h.in` with the version number filled in.
- `config.h`, the directory `retrodos` and the rule `magic/retrodos`, by which
  `file` recognizes our programs, come from Retro-DOS.
- `magic/` contains all rules as text. `make` also builds `file` for the Mac and
  uses it to compile them into `tools/file/magic.mgc`. This file goes to `\dos`.
- `file.c` is the actual program. Before that, `tools/file/main.c` expands
  wildcards such as `*.txt`.
