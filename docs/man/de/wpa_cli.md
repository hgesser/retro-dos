<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/wpa_cli.md)

# NAME

**wpa\_cli** - neu mit einem WLAN verbinden

# ÜBERSICHT

**wpa\_cli**
**reconfigure**

# BESCHREIBUNG

**wpa\_cli**
beendet die Verbindung zum WLAN, liest
*wpa\_supplicant.conf*
neu ein und verbindet sich mit einem der Netze darin.
Nach Änderungen an dieser Datei ist also kein Neustart nötig.
[iwlist](iwlist.md)
beschreibt die Datei.

**wpa\_cli**
wartet, bis die Verbindung steht oder kein Netz geklappt hat, und nennt dann den
Grund.
Retro-DOS versucht es danach weiter, auch wenn du
**wpa\_cli**
mit Strg-C beendest.

# DATEIEN

*&#92;dos&#92;etc&#92;wpa\_supplicant.conf*

> Namen und Passwörter der Netze, auf dem ersten Laufwerk ab C:, auf dem es die Datei
> gibt.

# RÜCKGABEWERT

0

> Verbunden.

1

> Keine Verbindung, oder WLAN ist nicht bereit.

2

> Falsche Parameter.

# BEISPIELE

	edit d:\dos\etc\wpa_supplicant.conf

	wpa_cli reconfigure

# GRENZEN

Das gleichnamige Programm unter Linux kennt viel mehr Befehle.

# SIEHE AUCH

[dmesg](dmesg.md),
[ipconfig](ipconfig.md),
[iwlist](iwlist.md)

Retro-DOS - 31. Dezember 2026
