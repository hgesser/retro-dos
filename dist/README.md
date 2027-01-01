# Image for SD cards and USB sticks

`retro-dos.img.zip` contains everything to start Retro-DOS on a Raspberry Pi 4B,
400, 5 or 500: the kernel, all programs, the firmware and the licenses. On the Pi
4B and 5 it has not been tested yet, and neither has their WLAN.

## Writing it

**Everything on the card or stick is lost.** It needs at least 256 MB.

- With [Raspberry Pi Imager](https://www.raspberrypi.com/software/) (macOS, Windows,
  Linux): under "OS" choose "Use custom" and then the `.zip` file. If it offers
  to customize the settings, decline, they are for Linux.
- Or unpack it and write `retro-dos.img` with any other program for images.

Then put the medium into the Pi and switch it on. The Pi 400 and 500 also start
from a USB stick if there is no SD card with a system.

Drive A: with the programs is in memory, changes there are gone after switching off.
Your own files belong on the medium itself: C: for an SD card, usually D: for a
stick. The rest of a larger medium stays unused.

For WLAN, create the file `dos/etc/wpa_supplicant.conf` on the medium, which other
computers can read and write, too. The [README](../README.md#wlan) of Retro-DOS shows
what goes in there.

## Building it

This needs `mtools` (`brew install mtools`) in addition to the tools for `make`.

1. `make firmware` fetches the Raspberry Pi firmware and the one of the WLAN chip, only
   needed once.
2. Commit and push all changes. The image names the commit it was built from, because
   the GPL demands that everybody can get the matching source code.
3. `make dist` builds `retro-dos.img` and `retro-dos.img.zip`. Only the second one
   belongs into git.

`image.sh` does the work. It creates both file systems from scratch and leaves
`disk.img` of the project alone.

## Licenses

In the image, the directory `licenses` holds all licenses and copyright notices.
`image.sh` collects them from the directories of the parts, so there is only one copy
of each in the project. Here in [`licenses`](licenses/readme.txt) is what has no other
place:

- `readme.txt`: the overview of all parts. A new part has to be added there, and its
  license in `image.sh`
- `raspberry-pi-firmware.txt`, `linux.txt`, `cypress.txt`, `synaptics.txt`: licenses of
  the firmware
- `bwfm.txt`: license of the OpenBSD driver that the one for the WLAN chip is based on
- `dtb-source`: source code of the two `.dtb` files. They come from Linux and are
  under version 2 of the GPL
