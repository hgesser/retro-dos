<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/host.md)

# NAME

**host** - die IP-Adressen zu einem Namen zeigen

# ÜBERSICHT

**host**
*name*
\[*server*]

# BESCHREIBUNG

**host**
schlägt nach, welche IP-Adressen zu dem
*name*
gehören, zum Beispiel die eines Webservers.
Zuerst sieht es in der Datei
*hosts*
nach, dann fragt es den DNS-Server aus
*resolv.conf*,
und wenn dort keiner steht, den vom Router.
Mit
*server*
fragt es diesen.

# DATEIEN

*a:&#92;dos&#92;etc&#92;hosts*

> Eigene Namen und Adressen.

*a:&#92;dos&#92;etc&#92;resolv.conf*

> DNS-Server und Endungen für Namen ohne Punkt.

# RÜCKGABEWERT

0

> Der
> *name*
> hat mindestens eine Adresse.

1

> Nichts gefunden, oder es gibt kein Netzwerk.

2

> Die Zahl der Parameter ist falsch.

# BEISPIELE

	host example.org

	host example.org 9.9.9.9

# SIEHE AUCH

[ipconfig](ipconfig.md),
[ping](ping.md)

Retro-DOS - 31. Dezember 2026
