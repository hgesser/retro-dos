# Libraries

`pack` belongs to Retro-DOS: a common interface for the three compressors
(`pack.h`), plus file names (`names.h`), the structure of ZIP files (`zip.h`) and
the main program of `gzip`, `bzip2` and `xz`.

`mtcp` belongs to Retro-DOS, too: the interface of mTCP (TCP/IP for DOS by Michael B.
Brutman, https://github.com/mbbrutman/mTCP) on top of the BDOS, so that programs
written for mTCP work here. It has the names from the headers of mTCP and is under
GPL 3 or later like those, see `mtcp/LICENSE`. So are the programs that use it. Only
what they need so far is there.

The rest comes from others, fetched on December 29 to 31, 2026:

| Directory | Source | License |
|---|---|---|
| `zlib` | zlib 1.4, https://zlib.net | zlib license, see `zlib/LICENSE` |
| `bzip2` | bzip2 1.0.8, https://sourceware.org/bzip2/ | BSD-style, see `bzip2/LICENSE` |
| `xz` | liblzma from XZ Utils 5.8.5, https://tukaani.org/xz/ | 0BSD, see `xz/COPYING.0BSD` |
| `magic` | file and libmagic 5.48, https://astron.com/pub/file/ | 2-clause BSD, see `magic/COPYING` |
| `mbedtls` | Mbed TLS 4.1.2 with TF-PSA-Crypto, https://github.com/Mbed-TLS/mbedtls | GPL 2 or later, or Apache 2.0, see `mbedtls/LICENSE` |
| `netsurf` | NetSurf 3.13 and seven libraries, https://www.netsurf-browser.org/ | NetSurf: GPL 2 only, see `netsurf/netsurf/COPYING`; libraries: MIT, see `COPYING` in their directories |

Except for one line these files are unchanged, only files that are not needed
are missing. `zlib/gzguts.h`, `xz/config.h` and `xz/signal.h` come from Retro-DOS.

## mbedtls

- Encryption for `wget`. Of the original only the files are here that this needs,
  all of them unchanged.
- `tls_config.h` and `crypto_config.h` select the parts we use: only a client, TLS
  1.2 and 1.3. `retrodos.c` is the connection to the system. These three files come
  from Retro-DOS.
- The random numbers come from the hardware (`kernel/rng.c`, BDOS function 116h).
  Without them there is no encryption.
- `wget` checks the certificate of the server with the list in `etc/ssl/cert.pem`,
  which goes to `\dos\etc\ssl`. It is `cacert.pem` of December 3, 2026 from
  https://curl.se/docs/caextract.html, unchanged. From time to time it needs to be
  replaced by a new one. Your own certificates can be added at the end.
- For a new version of Mbed TLS replace the files, and add those the compiler
  misses. Security updates are announced at https://github.com/Mbed-TLS/mbedtls.

## netsurf

- The web browser, `tools/netsurf/main.c` starts it. From `netsurf-all-3.13.tar.gz`
  (SHA-256 `a410a5494c0318ab93af8be03a6d5a35d2f86f1c7a17d82935470576d614da6f`): NetSurf
  3.13, libcss 0.9.3, libdom 0.5.0, libhubbub 0.4.0, libnsfb 0.2.3, libnsutils 0.1.2,
  libparserutils 0.2.6 and libwapcaplet 0.4.4.
- `import.sh` copies what we need from the unpacked archive, without changing it. It
  also creates what NetSurf generates when it is built: `generated`, most of `res` and
  a few files in the libraries. For that it needs gperf, perl and libpng. All of it is
  in the repository, so `make` does not need them.
- Left out are JavaScript, pictures, curl, and the user interfaces for other systems.
- `retrodos` comes from Retro-DOS: headers that are missing in our C library, the
  connection to screen, mouse and keyboard (`surface.c`), and paths (`unix.c`). For
  NetSurf `a:\dir\page.htm` is `/a:/dir/page.htm`. To leave the files unchanged, the
  linker redirects some functions to ours (`NS_WRAP` in `tools/netsurf/build.mk`).
- `res` goes to `\dos\netsurf`. The start page (`welcome.html`) and the test page
  (`test.html`, `test.css`) come from Retro-DOS.
- NetSurf is under GPL 2 only. So nothing under GPL 3, like `mtcp`, may be linked to it.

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
