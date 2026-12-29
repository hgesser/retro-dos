# Names of PCI and USB devices

Unchanged copies, fetched on December 29, 2026:

- `pci.ids`: https://pci-ids.ucw.cz/v2.2/pci.ids, version 2026.12.27
- `usb.ids`: http://www.linux-usb.org/usb.ids, version 2026.12.25

**License:** either the GNU General Public License, version 2 or later, or the
3-clause BSD license.

`make disk` copies both to `\dos` on drive A:, without comments and without the
variants of single devices (lines with two tabs). The kernel looks up names there
at boot and for `lspci` and `lsusb` (`kernel/ids.c`). If the files are missing, it
only shows the numbers. To update them, just replace the files here.
