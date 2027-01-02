Licenses of Retro-DOS and of everything that comes with it
==========================================================

Version @VERSION@

The source code of all programs here, including the parts from others but not
the Raspberry Pi firmware, is at

  https://github.com/hgesser/retro-dos
  commit @COMMIT@

The README files there tell what was changed in the parts from others.

Retro-DOS itself: kernel, C library and all programs not listed below
  Copyright (C) 2026 Hans-Georg Esser
  GNU GPL, version 2 or later: gpl-2.0.txt


Programs
--------

EDIT (edit.com, edit.hlp): FreeDOS EDIT 0.9c, based on D-Flat
  Authors: edit-authors.txt. https://github.com/boeckmann/edit
  GNU GPL, version 2: gpl-2.0.txt

GW-BASIC 2026 (gwbasic.com)
  Copyright (c) 2026 Eremey Valetov
  https://github.com/evvaletov/gw-basic-2026
  MIT license: gwbasic.txt

NC (nc.com, ncn.mnu, ncn.ext, tools.mnu): NCN 0.8, Network Commander for DOS
  Copyright (c) 2026 Kopf2k
  https://sourceforge.net/projects/dos-smb-commander/
  Mozilla Public License 2.0: mpl-2.0.txt
  Source code: directory tools/nc at the address above

NetSurf 3.13 (netsurf.com, directory netsurf), web browser
  Copyright 2003-2009 The NetSurf Browser Project and others, see about:credits
  https://www.netsurf-browser.org/
  GNU GPL, version 2, with an exception for OpenSSL: netsurf.txt
  Pictures: MIT license, see netsurf.txt
  Contains libcss, libdom, libhubbub, libnsbmp, libnsfb, libnsgif, libnsutils,
  libparserutils, libsvgtiny and libwapcaplet of the same project, MIT license: netsurf-libraries.txt

Dropbear 2026.95 (ssh.com, scp.com, ssh-keygen.com, sshd.com), SSH client and server
  Copyright (c) 2002-2020 Matt Johnston and others
  https://matt.ucc.asn.au/dropbear/dropbear.html
  MIT license and others: dropbear.txt
  Contains LibTomCrypt and LibTomMath by Tom St Denis and others: libtom.txt

TinyCC 0.9.28rc (devel\tcc.com, parts of devel\include and devel\lib\libtcc1.a),
C compiler, with changes
  Copyright (c) 2001-2006 Fabrice Bellard and others
  https://github.com/TinyCC/tinycc
  GNU LGPL, version 2 or later: lgpl-2.1.txt
  Source code: directory libs/tinycc at the address above

Vim 9.2.1653 (vim.com, directory vim), text editor, modified by Retro-DOS
  by Bram Moolenaar and others. https://github.com/vim/vim
  Vim license: vim.txt
  Its help (directory vim\doc): Open Publication License, version 1.0 or later,
  https://opencontent.org/openpub/. Modified, see vim\doc\retrodos.txt
  Source code and all changes: directory libs/vim at the address above

GNU Bash 5.3.20 (unix\bash.com), shell, modified by Retro-DOS
  Copyright (C) Free Software Foundation, Inc. https://www.gnu.org/software/bash/
  with GNU Readline 8.3, https://www.gnu.org/software/readline/
  GNU GPL, version 3 or later: bash.txt
  Source code and all changes: directory libs/bash at the address above

BusyBox 1.36.1 (unix\busybox.com), commands from Unix, modified by Retro-DOS
  Copyright (C) 1998-2015 Erik Andersen, Rob Landley, Denys Vlasenko and others.
  https://busybox.net
  GNU GPL, version 2: busybox.txt
  Source code and all changes: directory libs/busybox at the address above

pdpmake 2.0.4 (devel\make.com), make, with changes
  by Ron Yorston. https://github.com/rmyorston/pdpmake
  Public domain

netcat.com, httpserv.com, ircjr.com: from mTCP
  Copyright (C) Michael B. Brutman. https://github.com/mbbrutman/mTCP
  GNU GPL, version 3 or later: gpl-3.0.txt


Libraries inside the kernel and the programs
--------------------------------------------

lwIP 2.2.1 (kernel), TCP/IP
  Copyright (c) 2001-2004 Swedish Institute of Computer Science and others
  3-clause BSD license: lwip.txt

bwfm from OpenBSD (kernel), how to talk to the WLAN chip
  Copyright (c) 2010-2016 Broadcom Corporation
  Copyright (c) 2016,2017 Patrick Wildt
  ISC license: bwfm.txt

musl 1.1.21 (C library), mathematical functions and regular expressions
  Copyright (c) 2005-2014 Rich Felker, et al.
  Parts by Sun Microsystems, FreeBSD and Ville Laurikari (TRE)
  MIT license and others: musl.txt

Mbed TLS 4.1.2 with TF-PSA-Crypto (wget.com, netsurf.com)
  Copyright The Mbed TLS Contributors. https://github.com/Mbed-TLS/mbedtls
  Used under the GNU GPL, version 2 or later: mbedtls.txt

zlib 1.4 (programs for archives, file.com, netsurf.com)
  Copyright (C) Jean-loup Gailly and Mark Adler
  zlib license: zlib.txt

FreeType 2.15.0 (netsurf.com)
  Copyright (C) 1996-2026 by David Turner, Robert Wilhelm, and Werner Lemberg
  https://freetype.org
  Used under the GNU GPL, version 2 or later: gpl-2.0.txt

libpng 1.6.59 (netsurf.com)
  Copyright (c) Cosmin Truta, Glenn Randers-Pehrson and others
  libpng license: libpng.txt

libjpeg-turbo 3.2.2 (netsurf.com)
  This software is based in part on the work of the Independent JPEG Group.
  Copyright (C) Thomas G. Lane, Guido Vollbeding, D. R. Commander and others
  IJG license and 3-clause BSD license: libjpeg.txt

libwebp 1.6.0 (netsurf.com)
  Copyright (c) 2010 Google Inc.
  3-clause BSD license: libwebp.txt

bzip2 1.0.8 (programs for archives, file.com)
  Copyright (C) Julian Seward
  BSD-style license: bzip2.txt

liblzma from XZ Utils 5.8.5 (programs for archives, file.com)
  https://tukaani.org/xz/
  0BSD: xz.txt

file and libmagic 5.48 (file.com, magic.mgc)
  Copyright (c) Ian F. Darwin, Christos Zoulas and others
  2-clause BSD license: libmagic.txt


Fonts and data
--------------

DejaVu 2.37 (netsurf\fonts)
  Copyright (c) 2003 by Bitstream, Inc., (c) 2006 by Tavmjong Bah
  https://dejavu-fonts.github.io
  Bitstream Vera license: dejavu.txt

Spleen 8x16 (font of the text screen)
  Copyright (c) 2018-2026, Frederic Cambus
  2-clause BSD license: spleen.txt

font8x8 (font of GW-BASIC in graphics modes)
  Daniel Hepper, Marcel Sondaar, IBM. Public domain: font8x8.txt

pci.ids, usb.ids (names of devices, comments and variants removed)
  pci.ids: Copyright Martin Mares and Albert Pool. https://pci-ids.ucw.cz/
  usb.ids: maintained by Stephen J. Gowdy. http://www.linux-usb.org/
  Used under the GNU GPL, version 2 or later: gpl-2.0.txt

cert.pem (certificates of the authorities that Mozilla trusts)
  From https://curl.se/docs/caextract.html, unchanged
  Mozilla Public License 2.0: mpl-2.0.txt


Raspberry Pi firmware
---------------------

These files are not part of Retro-DOS, they are only on the same medium. They
come unchanged from https://github.com/raspberrypi/firmware
commit 9e4cd2592a1012a79b70e1abe6ed71953c4a0c37

start4.elf, fixup4.dat
  Copyright (c) 2006, Broadcom Corporation.
  Copyright (c) 2015, Raspberry Pi (Trading) Ltd
  Not free software. They may be passed on unchanged, and may only be used with
  a Raspberry Pi: raspberry-pi-firmware.txt

bcm2711-rpi-400.dtb, bcm2711-rpi-4-b.dtb
  Descriptions of the hardware from Linux, GNU GPL, version 2: linux.txt
  Source code: directory dtb-source, from https://github.com/raspberrypi/linux
  commit 303cc1dea26799eb7e81fc76d40779d8239eb01f. To build them:

  cd dtb-source
  cpp -nostdinc -undef -D__DTS__ -x assembler-with-cpp -I include \
      arch/arm/boot/dts/broadcom/bcm2711-rpi-400.dts | \
      dtc -@ -I dts -O dtb -o bcm2711-rpi-400.dtb -


Firmware of the WLAN chip
-------------------------

These files in \dos\firmware are not part of Retro-DOS either. The kernel only
copies them into the WLAN chip, whose own processor runs them. They come with
other names, but unchanged, from https://github.com/RPi-Distro/firmware-nonfree
commit 323b1ec66b69c7b8f0f5cfa47e282d085b2e129e

brcmfmac43455-sdio.bin, brcmfmac43455-sdio.clm_blob, brcmfmac43455-sdio.txt
  Copyright Cypress Semiconductor Corporation
  Not free software. They may be passed on unchanged, and may only be used with
  chips from Cypress: cypress.txt

brcmfmac43456-sdio.bin, brcmfmac43456-sdio.clm_blob, brcmfmac43456-sdio.txt
  Copyright Synaptics Incorporated
  Not free software. They may be passed on unchanged, and may only be used with
  chips from Synaptics: synaptics.txt
