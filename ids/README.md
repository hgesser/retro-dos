# Namen von PCI- und USB-Geräten

Unveränderte Kopien, geholt am 29. Dezember 2026:

- `pci.ids`: https://pci-ids.ucw.cz/v2.2/pci.ids, Version 2026.12.27
- `usb.ids`: http://www.linux-usb.org/usb.ids, Version 2026.12.25

**Lizenz:** wahlweise GNU General Public License ab Version 2 oder
3-Klausel-BSD-Lizenz.

`make disk` kopiert beide nach `\dos` auf Laufwerk A:, ohne Kommentare und ohne
die Varianten einzelner Geräte (Zeilen mit zwei Tabs). Der Kernel schlägt beim
Start und für `lspci` und `lsusb` darin nach (`kernel/ids.c`). Fehlen sie, zeigt er nur die Nummern. Zum
Aktualisieren genügt es, die Dateien hier zu ersetzen.
