# Retro-DOS

Retro DOS for the Raspberry Pi family

*[Deutsche Fassung](README.de.md)*

Retro-DOS is a small operating system in the style of MS-DOS that runs directly
on the Raspberry Pi, without Linux. Kernel and
programs are written in C and run as 64-bit code (AArch64), but it can also
run MS-DOS programs (x86) through an emulation layer.

It is tested on a **Raspberry Pi 400**, on a **Raspberry Pi 500** and in QEMU
(`raspi4b`). The Raspberry Pi 5 uses the same code as the Pi 500, but has not been
tested yet, see [below](#raspberry-pi-5-and-500). Other models are planned.

## Just try it on a Pi

You do not have to build anything. The finished image contains the whole system and is
made for the Raspberry Pi 4B, 400, 5 and 500:

1. **[Download retro-dos.img.zip](https://github.com/hgesser/retro-dos/raw/main/dist/retro-dos.img.zip)**
2. Write it to an SD card or a USB stick with
   [Raspberry Pi Imager](https://www.raspberrypi.com/software/): under "OS" choose
   "Use custom" and then the `.zip` file. **Everything on the card or stick is lost.**
3. Put it into the Pi, connect monitor and USB keyboard, and switch it on.

With a network cable, Retro-DOS is online at once. For WLAN it needs the
[name and password](#wlan) of yours.

Then `man` lists all programs and commands. More about the image is in
[`dist`](dist/README.md). If you want to build Retro-DOS yourself, see
[Building and running](#building-and-running).

## Structure

As in CP/M and MS-DOS there are three layers:

| Layer | Purpose |
|---|---|
| **BIOS** (`kernel/bios.h`, `kernel/bios_pi4.c`, `kernel/bios_pi5.c`) | everything that depends on the Pi model |
| **BDOS** (`kernel/bdos.c`) | files, drives, input and output, starting programs |
| **Programs** (`tools/`) | COMMAND.COM and all others |

Programs call the BDOS with the `SVC` instruction. The function numbers are those
of MS-DOS (`int 21h`), our own start at 100h. All of them are in a
[table](docs/bdos/README.md) that also covers MS-DOS and CP/M.

## What it can do

### Hardware

- Screen: 80 x 30 characters in 16 colors, code page 437, ANSI sequences for
  colors and cursor. Programs can switch to graphics with 640 x 480 pixels
  in 256 colors, or with all pixels of the monitor in true color
- USB keyboards with American, British, German or French layout, each keyboard with its
  own, see `man keyb`
- USB mice with wheel, also wireless ones that share a receiver with a keyboard
- Serial port for input and output, with umlauts in UTF-8
- Network by Ethernet and WLAN
- SD card, USB sticks and card readers, for reading and writing
- PCI Express and USB 2 and 3, also through hubs
- Storage devices, hubs, keyboards and mice can be plugged in and removed at any time
- List of all PCI and USB devices with their names at boot

### Drives and files

- FAT32 with long file names (VFAT)
- MBR partitions (including logical ones) and GPT, and media without partitions
- All FAT32 partitions get a drive letter automatically:

| Drive | Medium |
|---|---|
| A: | RAM disk from `disk.img`, changes are lost when the power goes off |
| C: | SD card |
| D: and up | USB storage and further partitions |

### COMMAND.COM

- Files: `copy`, `del`, `dir`, `move`, `ren`, `type`
- Directories: `cd`, `md`, `rd`
- Batch files: `call`, `echo`, `goto`, `if`, `pause`, `rem`, `shift`, and
  `autoexec.bat` at startup
- Others: `cls`, `color`, `date`, `exit`, `path`, `prompt`, `set`, `time`, `ver`
- Redirections and pipes: `<`, `>`, `>>` and `|`
- Line editor with earlier commands (arrow keys) and completion with Tab: files,
  programs from `PATH`, and pages after `man`
- Environment variables, Ctrl-C to cancel

### Languages

Messages are in English. After `set LANG=de` they are in German, and dates,
numbers and the keys for yes and no follow, too. To make this permanent, remove
the `rem` in front of that line in `autoexec.bat`.

At startup COMMAND.COM looks for `autoexec.bat` on C:, then on D: and so on, and runs
the first one that it finds, otherwise the one on A:. Drive A: forgets changes, so keep
your own one on another drive: `copy a:\autoexec.bat d:\`, then `edit d:\autoexec.bat`.
`dmesg -f system` shows which one ran.

COMMAND.COM, `nc` and our own programs know both languages. Boot messages, `edit`,
`gwbasic` and `file` are always in English. The kernel shows its messages before
any language is set.

### Programs

`man` shows help: `man` lists all pages, `man wget` explains `wget`. There is a
page for every program and command, also [here on GitHub](docs/man/en/README.md).

| Program | Purpose |
|---|---|
| `man` | manual pages in English and German, with colors and search |
| `edit` | text editor, FreeDOS EDIT |
| `bash` | the shell of Linux, for scripts and the command line, with history and completion, in `\dos\unix`, see `man bash` |
| `busybox` | `ls`, `grep`, `sed`, `awk`, `diff` and about 70 other commands from Unix, in `\dos\unix`, see `man busybox` |
| `vim`, `vi` | text editor Vim, with colors for C, BASIC, batch files and makefiles, see `man vim` |
| `nc` | file manager in the style of Norton Commander |
| `netcat` | sends and receives data over the network, as a client (`-target`) or server (`-listen`), see [here](tools/netcat/README.md) |
| `httpserv` | web server, shows a directory to browsers: `httpserv -doc_root d:\www -dir_indexes`, see [here](tools/httpserv/README.md) |
| `service` | starts a server when somebody connects, on a second processor core: `service 80 httpserv -doc_root d:\www`. `service` shows all of them, `service 80 off` removes one |
| `ircjr` | chat over IRC: `ircjr -nick Anna irc.libera.chat #retro`, not encrypted, see [here](tools/ircjr/README.md) |
| `gwbasic` | GW-BASIC with graphics (`SCREEN 1` and `2`), no sound yet |
| `gzip`, `bzip2`, `xz` | pack and unpack single files |
| `tar`, `zip`, `unzip` | archives, `tar` supports gzip, bzip2 and xz |
| `file` | tells from the content what a file contains |
| `df` | size and free space of the drives |
| `pifetch` | the most important facts about the computer next to a logo: model, processor, memory, network, drives |
| `lspci`, `lsusb` | devices on the PCI bus and on USB |
| `dmesg` | messages of the kernel, for example from booting: `dmesg \| less`, only problems with `dmesg -l warn,crit` |
| `reboot` | restarts the computer, `reboot 2` once from another partition, for example with Linux, `reboot tryboot` once with `tryboot.txt` instead of `config.txt` |
| `ipconfig` | network adapter with addresses and connection |
| `iwlist` | WLANs nearby with channel, signal and encryption |
| `wpa_cli` | `wpa_cli reconfigure` reads the names and passwords of WLANs again and connects |
| `arp` | shows which network adapters belong to IP addresses, `arp 192.168.1.1` asks for one |
| `host` | shows the addresses of a name, for example `host example.org` |
| `ntpdate` | sets the clock from a time server on the network |
| `wget` | downloads a file from a web server, for example `wget https://example.org/file.zip` |
| `ssh` | work on another computer, encrypted: `ssh pi@192.168.1.10`, see [below](#ssh) |
| `scp` | copy files from and to another computer, encrypted: `scp letter.txt pi@raspberry:`, `scp pi@raspberry:file d:\` |
| `ssh-keygen` | creates a key to log in without a password |
| `sshd` | lets you work in the running session from another computer, and copy files: `service 22 sshd`, see [below](#ssh) |
| `ping` | tests whether a device answers, for example `ping 192.168.1.1` or `ping example.org`, options `-n` count and `-l` size |
| `netsurf` | graphical web browser: `netsurf example.com`, `netsurf page.htm`, see [below](#web-browser) |
| `paint` | draw with the mouse, for testing graphics and mouse |
| `sniffer` | shows the packets on the network and writes files for Wireshark, for example `sniffer -run ping example.org`, see [here](tools/sniffer/README.md) |
| `keyb` | keyboard layout: `keyb gr` for all keyboards, `keyb fr 2` only for the second one, `keyb` lists them. For every start put it into `autoexec.bat` |
| `less` | shows a text file, forward and back and with search, also `dir \| less` |
| `find`, `more`, `sort` | search text, show it page by page, sort it |
| `touch` | set the time of a file |
| `tcc` | compiles C programs directly on the Pi, `devel d:` prepares a drive for that, see [below](#for-your-own-programs) |
| `make` | builds programs from several files, and only what has changed, see [below](#for-your-own-programs) |
| `x86` | runs programs for MS-DOS, see below |
| `hello`, `ctest` | example and test of the C library |

### Programs for MS-DOS

COMMAND.COM also starts `.com` and `.exe` files for MS-DOS. If a program was not
made for Retro-DOS, it passes it on to `x86`. This emulator executes the
instructions of an 80386 one after the other and passes calls of DOS
(`int 21h`) on to our own BDOS. So there is no emulated PC, and the programs work
with the same drives and files as all the others.

This is enough for programs in text mode, also those that write directly to the
screen memory (`B800h`), and even for the COMMAND.COM of MS-DOS 6.22. Not there yet:
graphics, files with file control blocks as in DOS 1, resident programs and a
coprocessor. Programs with a DOS extender find a DPMI host and up to 64 MB of memory.
More about it is in
[`tools/x86`](tools/x86/README.md).

### Programs from Unix

Programs that clearly come from the world of Unix, such as a shell, get a directory of their
own, `a:\dos\unix`. There are the shell `bash` and the commands of BusyBox, such as `ls`, `grep` and
`sed`. The directory is in the search path. If you use your own `autoexec.bat`, add it there:

    path a:\dos;a:\dos\unix;a:\dos\devel

All commands of BusyBox are in one program. `ls.com` is only a link to it, a text file with the line
`#!link busybox.com`. You can write such links yourself, to any program.

### For your own programs

Programs in C can be made directly on the Pi, with the compiler TCC in `a:\dos\devel`:

    devel d:
    cd d:\local\src
    copy a:\dos\devel\examples\*.*
    tcc hello.c

Among the examples are also a Snake, a drawing program for the mouse and a program for the
network. `make` builds all that also run on the Mac, and after a change only what is necessary.
The same `makefile` works there. TCC can even compile itself on the Pi.

If such a program crashes, Retro-DOS tells the function and the line:

    *** crash.com crashed: reading from address 0x0, a null pointer
        in boss_of(), crash.c line 15
        called from main(), crash.c line 36

The same compiler also runs on the Mac (`devel/mac/tcc`), and `devel/mac/cc` turns the same
sources into programs for the Mac, even with colors and keys. [`devel`](devel/README.md) tells
how the same source works for several systems, and how to create your own libraries.

The developer manual explains all of this step by step, with files, screen, graphics, network and
all functions of the system. `make -C manuals developer` creates it as a PDF, see
[`manuals`](manuals/README.md).

- C library in `libc/` with `stdio`, `stdlib`, `string`, `math`, `time`, regular
  expressions and functions for screen, keyboard, graphics and
  mouse (`video.h`)
- Every directory in `tools/` with C files automatically becomes a program
- Compression libraries in `libs/` with a common interface (`pack.h`), and one
  for recognizing file types (`magic.h`)
- A program is a `.com` file with a small header (`kernel/program.h`). The kernel
  checks it before the start
- Messages in several languages with `gettext` (`libintl.h`): write `_("text")` in
  the program and add the translation to `po/de.po`. `make po` collects new texts
- 2 MB of space per program, more is available through `malloc`. Larger programs get
  a place of their own in the free memory
- MMU and data cache are on, the processor runs at full speed
- Up to eight programs can call each other. Only the one started last is running

### What is still missing

Among other things sound and support for other Pi models.

### Web browser

A port of the browser [NetSurf](https://www.netsurf-browser.org/) in stages:

| Stage | Content | State |
|---|---|---|
| 1 | graphics with all pixels of the monitor, mouse (`paint`) | works on the Pi 500 |
| 2 | NetSurf shows a local page with CSS and tables | works on the Pi 500 |
| 3 | images: PNG, JPEG, GIF, WebP, BMP, ICO, simple SVG | works on the Pi 500 |
| 4 | pages from the network with HTTP and HTTPS, links, forms, cookies | works on the Pi 500 |
| 5 | smooth fonts, zoom, bookmarks, downloads | works on the Pi |

`netsurf example.com` opens a web page, `netsurf` alone a start page with links to test
pages, `netsurf page.htm` a file, `netsurf photo.jpg` a picture, `netsurf a:\` a
directory. All of this works in the address bar, too. Names without `http://` or
`https://` get `https://`, but IP addresses, names without a dot and those with a port
get `http://`.
Keys: Ctrl-Q quits, Ctrl-L goes to the address bar, F5 reloads the page, Esc stops
loading, Alt-Left and Alt-Right go back and forward, F3 and F4 make the page smaller and
larger, F2 brings back the normal size. With `set LANG=de` it speaks
German. It uses the whole screen, `-w 800 -h 600` makes it smaller.

Other words in the address bar, such as `ms-dos commands`, are looked up with DuckDuckGo,
on the command line it is `netsurf ? ms-dos commands`. Another search engine can be set in
`\dos\etc\netsurf.conf`, but Google's results need JavaScript. A device at home whose name
has no dot is found if it is in `\dos\etc\hosts`, or with a slash: `nas/`.

Ctrl-D adds the page to the bookmarks or removes it, Ctrl-B shows them. They are in
`\dos\etc\netsurf\bookmarks.htm`. Files that the browser cannot show, such as archives,
are saved in the current directory, Ctrl-S also saves the page or picture on the screen,
Esc cancels. Because drive A: forgets everything when the power goes off, better use
another drive, for example in `autoexec.bat`:

    set BOOKMARKS=d:\bookmarks.htm
    set DOWNLOADS=d:\files

There is no JavaScript, so some pages stay empty or incomplete. Cookies and logins are
forgotten when you quit. HTTPS needs the random numbers of the Pi, so it does not work in
QEMU, and the right date to check certificates (`ntpdate`). Its other files are in `\dos\netsurf`, a file
`\dos\etc\netsurf\Choices` can contain settings.

### Network

Retro-DOS connects by Ethernet or [WLAN](#wlan), a cable has priority.
At startup it asks for an IP address by DHCP and shows it at the prompt.
There are no interrupts: the kernel looks for packets while it waits for a key and
with most calls of the BDOS. While a program computes without calling it, packets
wait, up to 512 of them on the Pi 5 and 500 and 256 on the Pi 4 and 400.

The network was added in stages:

| Stage | Content | State |
|---|---|---|
| 1 | Pi 5 and 500: find the Ethernet adapter, detect the cable and speed (`ipconfig`) | works on the Pi 500 |
| 2 | Pi 5 and 500: send and receive packets (`arp`) | works on the Pi 500 |
| 3 | TCP/IP, DHCP and `ping` | works on the Pi 500 |
| 4 | Ethernet on the Pi 4 and 400 | works on the Pi 400 |
| 5 | UDP and DNS (`host`), time from the network (`ntpdate`) | works on the Pi 400, DNS also on the Pi 500 |
| 6 | TCP for programs, download by HTTP (`wget`) | works on the Pi 400 and 500 |
| 7 | Encryption, download by HTTPS (`wget`) | works on the Pi 400 and 500 |
| 8 | WLAN: find networks (`iwlist`), connect to open ones and with WPA2, read the settings again (`wpa_cli`) | works on the Pi 400 and 500 |

The Pi 4B and the Pi 5 have the same WLAN chip as the Pi 500, but WLAN has not been tested
there either.

#### WLAN

Retro-DOS reads names and passwords from `\dos\etc\wpa_supplicant.conf`, a file as on
Linux:

    country=DE
    network={
        ssid="name of the network"
        psk="password"
    }

Create it on the SD card or the USB stick, either on another computer or in Retro-DOS, here
on drive D:

    md d:\dos
    md d:\dos\etc
    copy a:\dos\etc\wpa_supplicant.conf d:\dos\etc
    edit d:\dos\etc\wpa_supplicant.conf
    wpa_cli reconfigure

From then on Retro-DOS connects at every start. `iwlist` shows the networks nearby,
`ipconfig` the connection, and `dmesg -f wlan` what has happened. Open networks and WPA2
work, WPA3 alone does not. More is in [`iwlist`](docs/man/en/iwlist.md).

#### Settings

The configuration is in text files in `\dos\etc`. Names and contents are the same as
in `/etc` on Linux:

| File | Content |
|---|---|
| `hosts` | addresses and names of devices, looked up first |
| `resolv.conf` | DNS servers (`nameserver`) and endings for names without a dot (`search`). Without a server, the one from DHCP is used |
| `ntp.conf` | time servers (`server` or `pool`), at first `pool.ntp.org` |
| `netsurf.conf` | search engine of the web browser (`search`), at first DuckDuckGo |
| `wpa_supplicant.conf` | names and passwords of WLANs, see [above](#wlan). Retro-DOS looks for it on all drives from `C:` on and only then on `A:`, so that the passwords do not get into this repository |
| `TZ` | time zone for `ntpdate` and `httpserv`, at first the one of Germany. The variable `TZ` has priority |
| `ssl\cert.pem` | certificates of the authorities that `wget` trusts with `https` |
| `httpserv.conf` | settings of the web server `httpserv`, which does not exist on Linux |
| `ircjr.conf` | settings of the IRC client `ircjr`, for example your name in the chat |

`make disk` copies these files from `etc` in this repository, so change them there:
drive A: forgets changes when the power goes off. At startup `autoexec.bat` calls
`ntpdate`, which asks a time server on the internet. Only if that does not work,
Retro-DOS asks for date and time. Summer time begins and ends with the next call of
`ntpdate`.

With `https`, `wget` makes sure that it talks to the right server. This needs the
right date, because certificates are only valid for some time. For a device with a
certificate of its own, add this to `cert.pem`, or use `--no-check-certificate`.
Then the data is encrypted, but nobody knows who is at the other end.

### SSH

`ssh user@host` opens an encrypted connection to a computer with Linux, macOS or another
system that has an SSH server. It came in stages:

| Stage | Content | State |
|---|---|---|
| 1 | `ssh`: log in with a password, check the key of the server, terminal for programs such as `vim` and `htop` | works on the Pi |
| 2 | log in with a key of your own (`ssh-keygen`), copy files (`scp`) | works on the Pi |
| 3 | a second CPU core for servers: the command `service` starts a program there when somebody connects, for example `httpserv` | works on the Pi |
| 4 | server: work on Retro-DOS from another computer, in the running session (`sshd`) | works on the Pi |
| 5 | copy files with `scp` and `sftp` of the other computer | works on the Pi |

At the first connection `ssh` shows the fingerprint of the server's key, asks whether it
is right and remembers it in `\dos\etc\ssh\known_hosts`. If a server has another key
later, `ssh` refuses the connection. Drive A: forgets this file when the power goes off.
With `HOME` it is in the directory `.ssh` on another drive, for example in
`autoexec.bat`:

    set HOME=d:\

`ssh-keygen` creates a key of your own. When the server knows its public part, `ssh` and
`scp` do not ask for a password any more. This takes it there:

    type d:\.ssh\id_ed25519.pub | ssh user@host "mkdir -p .ssh; cat >> .ssh/authorized_keys"

What the other computer prints has a black background. `~.` at the beginning of a line
ends a connection that does not answer any more. The encryption needs random numbers from
the hardware, so `ssh` does not work in QEMU. Help: `man ssh`,
`man scp`, `man ssh-keygen`.

`sshd` is the other direction: with `ssh pi@ADDRESS` from another computer you see the
screen of the Pi and work in the session that is running there. Only keys can log in, no
passwords. `sshd` shows the key of the Pi and tells where the public keys of the others
belong, then the service can start:

    set HOME=d:\
    sshd
    scp user@host:.ssh/id_ed25519.pub d:\.ssh\authorized_keys
    service 22 sshd

Enter, then `~.` leaves the session. The other computer can also copy files, with the
drive in the path. While a session is open this only works over the same connection,
`man sshd` shows how:

    scp letter.txt pi@ADDRESS:d:/texts/

## Building and running

Development takes place on macOS. You need `aarch64-elf-gcc` (version 16.2 is
used, at least 15 is necessary because of `#embed`), the matching binutils,
`make`, GNU gettext and QEMU. `make LANGUAGES=` works without gettext, then there
is only English.

The image for drive A: is not in the repository. Create it once:

```bash
hdiutil create -size 64m -layout MBRSPUD -fs "MS-DOS FAT32" -volname RETRODOS -o disk.dmg
```

```bash
mv disk.dmg disk.img
```

After that:

| Command | Effect |
|---|---|
| `make` | build everything that has changed |
| `make disk` | copy the programs, `etc` and `autoexec.bat` to `disk.img`, needs `mtools` (`brew install mtools`) |
| `make run` | start in QEMU with network, Ctrl-Q quits |
| `make dist` | build the image for SD cards and USB sticks, see [`dist`](dist/README.md) |
| `make firmware` | fetch the Raspberry Pi firmware for it, and the one of the WLAN chip |
| `make docs` | turn the [manual pages](man/README.md) and the [table of the BDOS functions](docs/bdos/README.md) into Markdown for GitHub |
| `make po` | take over new texts into the translations in `po/` |
| `make clean` | delete everything built, the images stay |

In QEMU, input comes from the terminal or from the window. A click into the window gives the
mouse to Retro-DOS, Ctrl-Option-G gives it back. QEMU does not emulate the USB controller
and the network adapter of the Pi 4. Instead `make run` connects a network adapter, a
keyboard and a mouse to another controller (`kernel/qemuusb.c`). Retro-DOS then reaches the internet, and the host at 10.0.2.2. The
other way round, single ports are possible: `make run FORWARD=8080:80` makes `httpserv`
visible at `http://localhost:8080`. There is no `https` in QEMU, because it has no random
numbers from the hardware.

### On the Pi

The easiest way is the finished image, see [above](#just-try-it-on-a-pi). If you build Retro-DOS yourself, these files go on a FAT32 partition:

- `pi4_firmware/config.txt`, `kernel8.img` and `disk.img` from this project
- only for the Pi 4B and 400: `start4.elf`, `fixup4.dat` and the `.dtb` file of
  the model from the Raspberry Pi firmware (link below). For the Pi 400 this is
  `bcm2711-rpi-400.dtb`, for the Pi 4B `bcm2711-rpi-4-b.dtb`

`start4.elf` and `fixup4.dat` must come from the same version of the firmware.
The `.dtb` file describes the hardware. Retro-DOS only looks there for the address of
the WLAN chip, but without it the Pi 400 does not start.

`ksync.sh` copies the three files from this project to a stick named `RDOSBOOT`.

### Raspberry Pi 5 and 500

`kernel8.img` is the same for all models. It recognizes the processor and chooses
the matching BIOS. The Pi 5 has its firmware in a chip on the board, so it only
needs the three files from this project, and neither `start4.elf` and `fixup4.dat`
nor a `.dtb` file. `os_check=0` in `config.txt` switches off the check for it. The
same stick can start a Pi 4 and a Pi 5.

All stages are tested on a Pi 500. A Pi 5 has not been tried yet, and QEMU does
not emulate it.

| Stage | Content | State |
|---|---|---|
| 1 | start, serial ports, RAM disk A:, COMMAND.COM | works on the Pi 500 |
| 2 | screen | works on the Pi 500 |
| 3 | SD card as C: | works on the Pi 500 |
| 4 | USB keyboards at the RP1 | works on the Pi 500 |
| 5 | USB media as D: and up | works on the Pi 500 |

The firmware decides about the resolution. Retro-DOS enlarges its 640 x 480
pixels as far as whole numbers allow and centers them. The monitor has to be
connected and switched on at boot.

It can also be operated through a serial port with 115200 baud. Both of these
work at the same time:

- the small connector labeled UART between the HDMI sockets of the Pi 5
- GPIO 14 and 15 at the 40-pin header, as on the Pi 4

On the Pi 500 use the second one. The kernel reports every step on the serial
ports. The digits 123 at the start are its first signs of life. `lsusb` shows
four USB buses, because the RP1 has two controllers.

## Sources

### Code and data from others

| What | Source | License | Here in |
|---|---|---|---|
| FreeDOS EDIT 0.9c, based on D-Flat | [boeckmann/edit](https://github.com/boeckmann/edit) | GPL 2 | [`tools/edit`](tools/edit/README.md) |
| GW-BASIC 2026 by Eremey Valetov | [evvaletov/gw-basic-2026](https://github.com/evvaletov/gw-basic-2026) | MIT | [`tools/gwbasic`](tools/gwbasic/README.md) |
| NCN 0.8 (Network Commander for DOS) by Kopf2k | [dos-smb-commander](https://sourceforge.net/projects/dos-smb-commander/) | MPL 2.0 | [`tools/nc`](tools/nc/README.md) |
| Netcat, HTTPServ and IRCjr from mTCP by Michael B. Brutman | [mbbrutman/mTCP](https://github.com/mbbrutman/mTCP) | GPL 3 or later | [`tools/netcat`](tools/netcat/README.md), [`tools/httpserv`](tools/httpserv/README.md), [`tools/ircjr`](tools/ircjr/README.md) |
| Mathematical functions from musl 1.1.21, originally FreeBSD and Sun | [musl.libc.org](https://musl.libc.org) | MIT and Sun license | [`libc/math`](libc/math/README.md) |
| TCP/IP: lwIP 2.2.1 by Adam Dunkels and others | [lwip-tcpip/lwip](https://github.com/lwip-tcpip/lwip) | 3-clause BSD | [`kernel/lwip`](kernel/lwip/README.md) |
| Encryption: Mbed TLS 4.1.2 with TF-PSA-Crypto by its contributors | [Mbed-TLS/mbedtls](https://github.com/Mbed-TLS/mbedtls) | GPL 2 or later, or Apache 2.0 | [`libs/mbedtls`](libs/README.md) |
| Certificates of the authorities that Mozilla trusts | [curl.se](https://curl.se/docs/caextract.html) | MPL 2.0 | [`etc/ssl`](etc/ssl/cert.pem) |
| C compiler: TinyCC 0.9.28rc by Fabrice Bellard and others | [repo.or.cz/tinycc](https://repo.or.cz/tinycc.git), [TinyCC/tinycc](https://github.com/TinyCC/tinycc) | LGPL 2 or later | [`libs/tinycc`](libs/README.md#tinycc) |
| Shell: GNU Bash 5.3.20 | [gnu.org/software/bash](https://www.gnu.org/software/bash/) | GPL 3 or later | [`libs/bash`](libs/README.md#bash) |
| Commands from Unix: BusyBox 1.36.1 | [busybox.net](https://busybox.net) | GPL 2 only | [`libs/busybox`](libs/README.md#busybox) |
| Text editor: Vim 9.2.1653 by Bram Moolenaar and others | [vim/vim](https://github.com/vim/vim) | Vim license, compatible with the GPL | [`libs/vim`](libs/README.md#vim) |
| `make`: pdpmake 2.0.4 by Ron Yorston | [rmyorston/pdpmake](https://github.com/rmyorston/pdpmake) | public domain | [`tools/make`](tools/make/README.md) |
| Regular expressions: TRE by Ville Laurikari, from musl 1.1.21 | [musl.libc.org](https://musl.libc.org) | 2-clause BSD and MIT | [`libc/regex`](libc/regex/README.md) |
| SSH: Dropbear 2026.95 by Matt Johnston and others, with LibTomCrypt and LibTomMath by Tom St Denis and others | [matt.ucc.asn.au/dropbear](https://matt.ucc.asn.au/dropbear/dropbear.html) | MIT and similar, public domain | [`libs/dropbear`](libs/README.md) |
| Web browser: NetSurf 3.13 by the NetSurf developers | [netsurf-browser.org](https://www.netsurf-browser.org/) | GPL 2 only, its libraries MIT | [`libs/netsurf`](libs/README.md) |
| Pictures: libpng 1.6.59 by Cosmin Truta, Glenn Randers-Pehrson and others | [libpng.org](http://www.libpng.org/pub/png/libpng.html) | libpng license | [`libs/png`](libs/README.md) |
| Pictures: libjpeg-turbo 3.2.2 by the Independent JPEG Group, D. R. Commander and others | [libjpeg-turbo.org](https://libjpeg-turbo.org) | IJG license, 3-clause BSD | [`libs/jpeg`](libs/README.md) |
| Fonts: FreeType 2.15.0 by David Turner, Robert Wilhelm, Werner Lemberg and others | [freetype.org](https://freetype.org/) | GPL 2 or later, or FreeType license | [`libs/freetype`](libs/README.md) |
| Fonts: DejaVu 2.37 by Bitstream, Tavmjong Bah and the DejaVu developers | [dejavu-fonts.github.io](https://dejavu-fonts.github.io/) | Bitstream Vera license, changes public domain | [`libs/netsurf/res/fonts`](libs/netsurf/res/fonts/license.txt) |
| Pictures: libwebp 1.6.0 by Google | [developers.google.com/speed/webp](https://developers.google.com/speed/webp) | 3-clause BSD | [`libs/webp`](libs/README.md) |
| Compression: zlib 1.4 by Jean-loup Gailly and Mark Adler | [zlib.net](https://zlib.net) | zlib license | [`libs/zlib`](libs/README.md) |
| Compression: bzip2 1.0.8 by Julian Seward | [sourceware.org/bzip2](https://sourceware.org/bzip2/) | BSD-style | [`libs/bzip2`](libs/README.md) |
| Compression: liblzma from XZ Utils 5.8.5 | [tukaani.org/xz](https://tukaani.org/xz/) | 0BSD | [`libs/xz`](libs/README.md) |
| File types: file and libmagic 5.48 by Ian Darwin, Christos Zoulas and others | [astron.com](https://astron.com/pub/file/), [file/file](https://github.com/file/file) | 2-clause BSD | [`libs/magic`](libs/README.md) |
| Font Spleen 8x16 by Frederic Cambus | [fcambus/spleen](https://github.com/fcambus/spleen) | 2-clause BSD | [`fonts`](fonts/LICENSE.spleen) |
| Font font8x8 by Daniel Hepper | [dhepper/font8x8](https://github.com/dhepper/font8x8) | public domain | [`fonts`](fonts/README.font8x8) |
| Names of PCI devices | [pci-ids.ucw.cz](https://pci-ids.ucw.cz/) | GPL 2 or later, or 3-clause BSD | [`ids`](ids/README.md) |
| Names of USB devices | [linux-usb.org](http://www.linux-usb.org/usb-ids.html) | GPL 2 or later, or 3-clause BSD | [`ids`](ids/README.md) |

The README in the directory of each program tells what was changed in it.
GW-BASIC 2026 is itself based on the assembly sources
[published by Microsoft](https://github.com/microsoft/GW-BASIC).

### Required, but not in the source code

- Raspberry Pi firmware: [raspberrypi/firmware](https://github.com/raspberrypi/firmware/tree/master/boot).
  `make firmware` fetches the files for the Pi 4B and 400. They are only in the
  finished image in `dist` and keep their own licenses, see
  [`dist/licenses`](dist/licenses/readme.txt)
- Firmware of the WLAN chip: [RPi-Distro/firmware-nonfree](https://github.com/RPi-Distro/firmware-nonfree).
  `make firmware` fetches it, too, and `make disk` copies it to `\dos\firmware`. Without
  it everything else works, but not WLAN. The driver is based on `bwfm` from
  [OpenBSD](https://github.com/openbsd/src/tree/master/sys/dev/ic)

### For reference

Addresses, registers and procedures of the Pi 4 and 5 that were needed for the drivers
were looked up here:

- [Circle](https://github.com/rsta2/circle) by Rene Stange:
  [SD card](https://github.com/rsta2/circle/blob/master/addon/SDCard/emmc.cpp)
  and [PCI Express](https://github.com/rsta2/circle/blob/master/lib/bcmpciehostbridge.cpp)
- Linux for the Raspberry Pi:
  [SD controller](https://github.com/raspberrypi/linux/blob/rpi-6.6.y/drivers/mmc/host/sdhci-iproc.c)
  and [PCI Express](https://github.com/raspberrypi/linux/blob/rpi-5.10.y/drivers/pci/controller/pcie-brcmstb.c)
- Network controller of the Pi 4: [U-Boot](https://github.com/u-boot/u-boot/blob/v2024.10/drivers/net/bcmgenet.c)
  and [Linux](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/net/ethernet/broadcom/genet/bcmgenet.c)
- USB controller of `make run`: [Linux](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/usb/dwc2/hw.h)
- Random numbers: [Linux](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/char/hw_random/iproc-rng200.c)
- Pi 5: [device tree](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/arch/arm64/boot/dts/broadcom/bcm2712.dtsi)
  and [USB controllers of the RP1](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/arch/arm64/boot/dts/broadcom/rp1.dtsi),
  [PCI Express](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/pci/controller/pcie-brcmstb.c),
  [pins of the RP1](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/pinctrl/pinctrl-rp1.c)
  and [network controller](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/net/ethernet/cadence/macb_main.c)
  in Linux, [Arm Trusted Firmware](https://github.com/ARM-software/arm-trusted-firmware/tree/master/plat/rpi/rpi5)
  and the [documentation of config.txt](https://www.raspberrypi.com/documentation/computers/config_txt.html)

## License

Copyright (C) 2026-2027 Hans-Georg Eßer

Retro-DOS is free software. You can redistribute it and modify it under the terms
of the GNU General Public License, version 2 or (at your option) any later
version, see [`LICENSE`](LICENSE). It comes without any warranty.

This covers everything in this repository except the parts taken from others.
They keep the licenses from the table above. In their directories (`tools/edit`,
`tools/gwbasic`, `tools/make`, `tools/nc`, `tools/netcat`, `tools/httpserv`, `tools/ircjr`,
`libc/math`, `libc/regex`, `libs/zlib`, `libs/bzip2`, `libs/xz`, `libs/magic`, `libs/png`, `libs/jpeg`, `libs/webp`, `libs/freetype`, `libs/tinycc`, `libs/dropbear`, `libs/vim/patches`, `libs/bash/patches`, `libs/busybox/patches` and the libraries in `libs/netsurf`) our changes and additions are under the
license of the directory as well. The fonts, the lists in `ids` and the
certificates in `etc/ssl` also keep their own licenses. `libs/mtcp` is ours, but
under GPL 3 or later like the programs from mTCP that use it.

Since `edit` is under version 2 of the GPL and contains parts of our C library,
code for `libc`, `tools/crt0.S` and the helper functions must be compatible with
version 2.
