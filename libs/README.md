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
| `freetype` | FreeType 2.15.0, https://freetype.org | GPL 2 or later, or FreeType license, see `freetype/LICENSE.TXT` |
| `dropbear` | Dropbear 2026.95 with LibTomCrypt 1.18.2 and LibTomMath, https://matt.ucc.asn.au/dropbear/dropbear.html | MIT and similar, see `dropbear/LICENSE`; the libraries: see `LICENSE` in their directories |
| `tinycc` | TinyCC 0.9.28rc, commit `ec246b34fea6d0ff5851f954194a9cfa392067ce`, https://github.com/TinyCC/tinycc | LGPL 2 or later, see `tinycc/COPYING`; `lib/lib-arm64.c` MIT-like, see there |
| `bash` | GNU Bash 5.3 with patches 1 to 20 and its GNU Readline 8.3, https://ftp.gnu.org/gnu/bash/ | GPL 3 or later, see `bash/COPYING` |
| `busybox` | BusyBox 1.36.1, https://busybox.net | GPL 2 only, see `busybox/LICENSE` |
| `vim` | Vim 9.2.1653, https://github.com/vim/vim | Vim license, see `vim/LICENSE` |
| `netsurf` | NetSurf 3.13 and ten libraries, https://www.netsurf-browser.org/ | NetSurf: GPL 2 only, see `netsurf/netsurf/COPYING`; libraries: MIT, see `COPYING` in their directories |
| `png` | libpng 1.6.59, http://www.libpng.org/pub/png/libpng.html | libpng license, see `png/LICENSE` |
| `jpeg` | libjpeg-turbo 3.2.2, https://libjpeg-turbo.org | IJG license and 3-clause BSD, see `jpeg/LICENSE.md` and `jpeg/README.ijg` |
| `webp` | libwebp 1.6.0, https://developers.google.com/speed/webp | 3-clause BSD, see `webp/COPYING` and `webp/PATENTS` |

Except for one line and for `tinycc`, `vim`, `bash` and `busybox` these files are unchanged, only files that are not needed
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

## tinycc

- The C compiler. `tools/tcc/main.c` contains all of it with `#include`, `tools/tcc/build.mk`
  builds it for the Pi and for the Mac, and collects what goes to `\dos\devel`. More is in
  [`devel`](../devel/README.md).
- From the archive of the commit (SHA-256
  `2ec0af349db3f884080e94e2a9819946ae5016bc423766a7d943394658a3af61`) only what is needed for
  ARM64 is here. `config.h`, `tccretro.c` and `retrodos` come from Retro-DOS.
  `tccretro.c` writes programs with the header from `kernel/program.h` and the list of
  addresses that `tools/crt0.S` adjusts. Behind the program it puts the names of the functions
  and the lines, for the message after a crash. They come from the debug information in the
  format stabs, which is on by default here.
- Changed in the original files, mostly marked with `TCC_TARGET_RETRODOS`:
  - `tcc.h`, `libtcc.c`, `tcc.c`: paths with `\` and `;`, C23 as the standard, `name.com` as
    the result, no `-run` and no `-shared`
  - `tccelf.c`, `arm64-gen.c`: our output, addresses without a table (GOT)
  - `tccpp.c`: `__RETRODOS__`, UTF-8 in strings becomes CP437, Ctrl-Z at the end of a file
  - `tccgen.c`, `include/tccdefs.h`: attributes such as `[[noreturn]]`, `bool`, `nullptr`
    and other words of C23
  - `arm64-asm.c`: `svc`, `brk` and `hlt`. A register variable with `"+r"` was not loaded
- The test program of the C library checks the compiler, too:
  `devel/mac/tcc tools/ctest/ctest.c`.

## vim

- The editor. `tools/vim` builds it, `tools/vi` is a second name for it. It has scripts and
  colors (`FEAT_NORMAL`), but no mouse.
- `doc.py`, called by `import.sh`, takes over the help: without what is about other systems,
  and with a new list of subjects. Our own page is `disk/doc/retrodos.txt`, also
  import again after changing it. The help is under the Open Publication License, which
  wants our changes to be mentioned there.
- The list `languages` in `import.sh` says for which types of files there are colors. To add
  one, write its name there and run `import.sh` again. Some need more files, see `files`.
- `src` and `runtime` only contain what `import.sh` copies from the archive. Do not change
  anything there, it is lost with the next version. What goes to `\dos\vim` is in `runtime`
  and, if it is ours, in `disk`.
- `retrodos` comes from Retro-DOS and takes the place of `os_unix.c` and `os_win32.c`.
  `auto/config.h` is what `configure` would write, and selects the parts of Vim.
  `os_retrodos.c` has the files, the keyboard and the screen, `termcap.c` the sequences of
  the screen and the keys. What Vim misses in the C library belongs into `libc`.
- Inside of Vim all text is UTF-8. `os_retrodos.c` converts at the border: the screen, the
  keyboard, names of files, commands and variables have CP437. `os_retrodos.h` has macros for
  the functions of the C library that take names. Vim converts the texts in files itself, with
  the `iconv()` of NetSurf. What it tries first is in `disk/vimrc`.
- `patches` are the few changes without which it does not work, one file for each purpose:
  the name of our header, texts in CP437, a slash, and safe swap files. They are under the Vim license.
- For a new version: download the archive, change `VERSION` and `SHA256` in `import.sh` and run

      bash libs/vim/import.sh vim-v9.2.1653.tar.gz
      make
      python3 libs/vim/test.py

  If a patch does not fit, `import.sh` names it and leaves `src` as it was. If Vim wants a new
  function from the system, the linker tells its name, it begins with `mch_`. `test.py`
  types into Vim in QEMU and compares the files afterwards. Then change the version number
  here, in both `README`s and in `dist/licenses/readme.txt`.

## bash

- The shell. `tools/bash` builds it, it goes to `\dos\unix`. `etc/bash.bashrc` is what it
  reads first at the keyboard.
- `src` only contains what `import.sh` copies from the archive or makes with programs of Bash:
  `syntax.c`, `version.h` and the `.c` files for the `.def` files in `builtins`. Do not change
  anything there, it is lost with the next version.
- `retrodos` comes from Retro-DOS. `config.h` is what `configure` would write, and selects the
  parts of Bash: no jobs yet. `procsub.c` has `<(command)` and `>(command)`, which work with
  temporary files instead of named pipes. `termcap.c` tells the line editor what
  the screen can do, and `etc/inputrc` has its keys. `unix.c` has what Bash expects from Unix: names with slashes, `/dev/null`, `/bin/sh`, what is a program, and
  the conversion of `PATH`. What is of use for other programs, too, belongs into `libc`.
- `patches` are the changes to Bash itself: `a:/` is a full path, `;` separates in `PATH`, `.com`
  is appended, and `\r` at the end of lines is ignored. The second one is for readline, the
  line editor: characters of CP437, names with a drive, and `ls` instead of `ls.com`. The third one calls `procsub.c`, and
  with the fourth one Ctrl-C also ends the script that started this one. They are under the GPL 3 or later.
- For a new version: put the archive and the patches into one directory, change the lines at
  the beginning of `import.sh` and run

      bash libs/bash/import.sh directory
      make

  Then change the version number here, in both `README`s and in `dist/licenses/readme.txt`.

## dropbear

- The SSH client, `scp` and the server. `tools/ssh/main.c`, `tools/scp/main.c` and
  `tools/sshd/main.c` start them.
  `tools/ssh-keygen` is our own program on top of it. `import.sh` copies what we need from the
  unpacked `dropbear-2026.95.tar.bz2` (SHA-256
  `931b8ed5e8f5493951af656bf0e52164e7cc49a073f8942fabb580472680ad36`), without changing
  it, and creates `src/default_options_guard.h` like the Makefile of Dropbear.
- `retrodos` comes from Retro-DOS. `localoptions.h` selects the parts, `config.h` is what
  `configure` would write. `unix.h` and `unix.c` are the part of Unix that Dropbear
  needs: sockets and `select()` on top of the BDOS, a terminal, and the directory
  `~/.ssh`. To leave the files unchanged, the linker redirects some functions to ours
  (`DB_WRAP` in `tools/ssh/build.mk`).
- `scp` normally starts `ssh` as a second program and talks to it through pipes. Here both
  are in `scp.com` and take turns: `retrodos/process.c` has the pipes, a stack for `ssh`
  and functions such as `vfork()` and `waitpid()`. The variables of Dropbear are only
  good for one connection, so there can be only one `ssh` in a program.
- `retrodos/scp.c` converts names. It also makes sure that a name from a server has no
  characters that mean something here, such as the backslash.
- The server shows everybody the session that is running. `retrodos/server.c` takes the
  place of `svr-chansession.c`, which would start programs. `retrodos/mirror.c` gets the
  screen from the kernel (BDOS function 129h), sends what is different, and types the
  keys (12Ah). There are no passwords, only keys, and nothing is passed on.
- Dropbear has no server for SFTP, so `retrodos/sftp.c` is our own one: version 3 of the
  protocol. `retrodos/rcp.c` is the other side for older versions of `scp`, also for the
  one here. Both work in small steps, so that the session goes on at the same time.
  `retrodos/names.c` turns the paths of the others into ours. No name may lead out of its
  directory.
- `retrodos/keyfile.c` reads private keys in the format of OpenSSH.
- `retrodos/terminal.c` behaves like the console of Linux and knows UTF-8. It keeps its
  own copy of the screen and only prints what is different, so that our console and a
  terminal on the serial port need to know few sequences. `retrodos/keys.c` sends the
  keys as Linux does.
- The random numbers come from the hardware (`kernel/rng.c`, BDOS function 116h).
  Without them there is no connection.
- Security updates matter here. They are announced in the file `CHANGES` and at
  https://matt.ucc.asn.au/dropbear/dropbear.html.

## netsurf

- The web browser, `tools/netsurf/main.c` starts it. From `netsurf-all-3.13.tar.gz`
  (SHA-256 `a410a5494c0318ab93af8be03a6d5a35d2f86f1c7a17d82935470576d614da6f`): NetSurf
  3.13, libcss 0.9.3, libdom 0.5.0, libhubbub 0.4.0, libnsbmp 0.1.8, libnsfb 0.2.3,
  libnsgif 1.0.1, libnsutils 0.1.2, libparserutils 0.2.6, libsvgtiny 0.1.9 and
  libwapcaplet 0.4.4.
- `import.sh` copies what we need from the unpacked archive, without changing it. It
  also creates what NetSurf generates when it is built: `generated`, most of `res` and
  a few files in the libraries. For that it needs gperf, perl and libpng. All of it is
  in the repository, so `make` does not need them.
- Left out are JavaScript, curl, and the user interfaces for other systems.
  `retrodos/fetch_http.c` takes the place of curl: HTTP/1.1 with several connections at a
  time. `retrodos/secure.c` adds TLS to it, with `mbedtls`.
- Bookmarks and downloads are in `retrodos/bookmarks.c` and `retrodos/download.c`.
- `retrodos` comes from Retro-DOS: headers that are missing in our C library, the
  connection to screen, mouse and keyboard (`surface.c`), drawing of scaled pictures
  and filled paths (`plot.c`), a small reader for XML with the functions of expat that
  libdom calls (`expat.c`), and paths (`unix.c`). For
  NetSurf `a:\dir\page.htm` is `/a:/dir/page.htm`. To leave the files unchanged, the
  linker redirects some functions to ours (`NS_WRAP` in `tools/netsurf/build.mk`).
- `res` goes to `\dos\netsurf`. The start page (`welcome.html`) and the test pages
  (`test.html`, `test.css`, `images.html`, `images`) come from Retro-DOS.
- SVG is limited to simple drawings: libsvgtiny knows no filters, masks or styles in
  CSS, and ignores `x` and `y` of `<use>`.
- NetSurf is under GPL 2 only. So nothing under GPL 3, like `mtcp`, may be linked to it.
  Mbed TLS is used under GPL 2.

## freetype, and the DejaVu fonts

- FreeType draws the letters of `netsurf`. `import-fonts.sh` copies what we need from the
  unpacked archives, without changing it: `freetype-2.15.0.tar.xz` (SHA-256
  `93cd47eb719c325107f2d3cf087d06299e944c3b48a40b55537302304dea1dd5`) and
  `dejavu-fonts-ttf-2.37.tar.bz2`
  (`fa9ca4d13871dd122f61258a80d01751d603b4d3ee14095d65453b4e846e17d7`).
- Only TrueType fonts work, and only our own come to it, never those from web pages. The
  script writes the list of modules and the options to `freetype/config`.
- FreeType is used under GPL 2 here, because its other license does not fit to it.
- The fonts go to `\dos\netsurf\fonts`. For italic letters with serifs or of fixed width
  `netsurf/retrodos/font.c` leans the normal ones.

## png, jpeg, webp

- They read pictures for `netsurf`. `import-images.sh` copies the files we need for
  reading from the unpacked archives, without changing them:
  `libpng-1.6.59.tar.xz` (SHA-256
  `d80dd2a38a37f803cb9b6ac7b14bd6e74ddc3b654780a8380bdf93523fdb4389`),
  `libjpeg-turbo-3.2.2.tar.gz`
  (`6d47c2b56790451c118a7a5d6a905c7a0f0ca51ba7adeaf5321f576d95ed385a`) and
  `libwebp-1.6.0.tar.gz`
  (`e4ab7009bf0629fd11982d4c2aa83964cf244cffba7347ecd39019a9e38c4564`).
- The script also fills in the headers that describe the system: `png/pnglibconf.h`
  without the functions for writing, and `jconfig.h`, `jconfigint.h`, `jversion.h` and
  `neon-compat.h` in `jpeg`.
- All three use the vector unit. They are built by `tools/netsurf/build.mk`.
- They read files from strangers, so security updates matter here.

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

## busybox

- `ls`, `grep`, `sed` and many other commands from Unix in one program. `tools/busybox` builds
  it, it goes to `\dos\unix`, with a link for every command in `commands.txt`. What a link is
  says `kernel/program.h`.
- `options` selects the commands and their features, with the names of BusyBox. `NAME=32` sets
  a number.
- `src` and `commands.txt` only contain what `import.sh` copies from the archive or makes with
  programs of BusyBox: the files in `include` with the configuration, the tables and the help.
  Do not change anything there, it is lost with the next version.
- `retrodos` comes from Retro-DOS. The headers take the place of those in Unix, and `unix.c` has
  the functions: names with slashes, the ends of lines, patterns in COMMAND.COM, and how
  programs start. At the top of `unix.c` is which commands leave every byte as it is.
- `patches` are the changes to BusyBox itself. They are under the GPL 2.
- BusyBox is only under version 2 of the GPL. So nothing under version 3 may become part of this
  program, such as `mtcp` or `bash`.
- For another command add its name to `options`. For a new version put the archive into a
  directory and change the lines at the beginning of `import.sh`. In both cases run

      bash libs/busybox/import.sh directory
      make

  Then add the command to the pages `busybox.1` in `man`, or change the version number here, in
  `tools/busybox/build.mk`, in both `README`s and in `dist/licenses/readme.txt`.
