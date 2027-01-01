Retro-DOS for the Raspberry Pi 4B, 400, 5 and 500
Version @VERSION@

A small operating system in the style of MS-DOS. "dir a:\dos" shows the
programs. Drive A: is in memory: whatever you change there is gone after
switching off. Keep your own files on this medium, it is C: as an SD card and
usually D: as a USB stick.

A network cable works at once. For WLAN, create the file
\dos\etc\wpa_supplicant.conf on this medium, with the name and password of yours:

  country=DE
  network={
      ssid="name of the network"
      psk="password"
  }

"man iwlist" tells more about it.

What is what on this medium:

  config.txt, kernel8.img     settings for the firmware and the kernel
  disk.img                    drive A: with all programs
  start4.elf, fixup4.dat,
  bcm2711-*.dtb               Raspberry Pi firmware, for the Pi 4B and 400
  licenses                    licenses and copyright notices

Copyright (C) 2026 Hans-Georg Esser
Retro-DOS is free software under the GNU General Public License, version 2 or
later. It comes without any warranty. Parts of it come from others and have
their own licenses, see licenses\readme.txt.

Source code: https://github.com/hgesser/retro-dos
This image was built from commit
@COMMIT@
