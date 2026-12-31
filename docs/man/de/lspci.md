<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/lspci.md)

# NAME

**lspci** - die Geräte am PCI-Bus auflisten

# ÜBERSICHT

**lspci**
\[**-n** | **-nn**]

# BESCHREIBUNG

**lspci**
zeigt die Geräte am PCI-Bus mit Art, Hersteller und Namen.
Am Raspberry Pi sind das nur wenige, etwa der Controller für USB.

# OPTIONEN

**-n**

> Zahlen statt Namen zeigen.

**-nn**

> Beides zeigen.

# DATEIEN

*a:&#92;dos&#92;pci.ids*

> Namen von Herstellern und Geräten.

# RÜCKGABEWERT

0

> Es gibt Geräte.

1

> Kein Gerät gefunden.

2

> Eine Option ist falsch.

# SIEHE AUCH

[lsusb](lsusb.md)

Retro-DOS - 31. Dezember 2026
