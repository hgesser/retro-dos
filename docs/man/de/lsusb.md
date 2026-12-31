<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/lsusb.md)

# NAME

**lsusb** - die USB-Geräte auflisten

# ÜBERSICHT

**lsusb**
\[**-t**]

# BESCHREIBUNG

**lsusb**
zeigt alle USB-Geräte mit Hersteller und Namen, auch solche, die gerade erst
angesteckt wurden.

# OPTIONEN

**-t**

> Einen Baum zeigen: welches Gerät an welchem Anschluss hängt, seine Art und
> seine Geschwindigkeit.

# DATEIEN

*a:&#92;dos&#92;usb.ids*

> Namen von Herstellern und Geräten.

# RÜCKGABEWERT

0

> Es gibt Geräte.

1

> Kein Gerät gefunden.

2

> Eine Option ist falsch.

# SIEHE AUCH

[df](df.md),
[lspci](lspci.md)

Retro-DOS - 31. Dezember 2026
