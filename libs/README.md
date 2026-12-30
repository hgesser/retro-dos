# Libraries

`pack` belongs to Retro-DOS: a common interface for the three compressors
(`pack.h`), plus file names (`names.h`), the structure of ZIP files (`zip.h`) and
the main program of `gzip`, `bzip2` and `xz`.

`mtcp` belongs to Retro-DOS, too: the interface of mTCP (TCP/IP for DOS by Michael B.
Brutman, https://github.com/mbbrutman/mTCP) on top of the BDOS, so that programs
written for mTCP work here. It has the names from the headers of mTCP and is under
GPL 3 or later like those, see `mtcp/LICENSE`. So are the programs that use it. Only
what they need so far is there.

The rest comes from others, fetched on December 29 and 30, 2026:

| Directory | Source | License |
|---|---|---|
| `zlib` | zlib 1.4, https://zlib.net | zlib license, see `zlib/LICENSE` |
| `bzip2` | bzip2 1.0.8, https://sourceware.org/bzip2/ | BSD-style, see `bzip2/LICENSE` |
| `xz` | liblzma from XZ Utils 5.8.5, https://tukaani.org/xz/ | 0BSD, see `xz/COPYING.0BSD` |
| `magic` | file and libmagic 5.48, https://astron.com/pub/file/ | 2-clause BSD, see `magic/COPYING` |
| `mbedtls` | Mbed TLS 4.1.2 with TF-PSA-Crypto, https://github.com/Mbed-TLS/mbedtls | GPL 2 or later, or Apache 2.0, see `mbedtls/LICENSE` |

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
