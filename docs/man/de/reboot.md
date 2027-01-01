<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/reboot.md)

# NAME

**reboot** - den Computer neu starten, auch mit einem anderen System

# ÜBERSICHT

**reboot**
\[**-f**]
\[*partition*]
\[**tryboot**]

# BESCHREIBUNG

**reboot**
startet den Raspberry Pi neu, als hättest du ihn aus- und wieder eingeschaltet.
Alles, was nur auf Laufwerk A: liegt, geht verloren.

Sind auf der SD-Karte oder dem USB-Stick mehrere Systeme, kannst du ein anderes wählen.
Die Wahl gilt nur für den nächsten Start.
Danach startet wieder das übliche System.

Vor dem Neustart prüft
**reboot**,
ob es die Dateien dafür gibt.
Läuft gerade ein Server von
[service](service.md),
bittet es ihn, sich zu beenden, und wartet bis zu fünf Sekunden.

# OPTIONEN

*partition*

> Von der Partition mit dieser Nummer starten, 1 bis 62.
> Sie braucht ein FAT-Dateisystem und eine eigene
> *config.txt*.
> Die Nummern zeigt
> [df](df.md).
> 0 bedeutet dasselbe wie keine Nummer.

**tryboot**

> Die Firmware liest
> *tryboot.txt*
> statt
> *config.txt*.

**-f**

> Neu starten, ohne etwas zu prüfen oder auf etwas zu warten.

# RÜCKGABEWERT

1

> Der Neustart war nicht möglich.

2

> Eine Option ist falsch.

# BEISPIELE

	reboot

	reboot 2

	reboot tryboot

# EINSCHRÄNKUNGEN

Die Nummer wählt nicht zwischen SD-Karte und USB-Stick.
Die Firmware nimmt das erste Medium in ihrer eigenen Reihenfolge, sie steht in der
Einstellung
`BOOT_ORDER`
ihres EEPROM.

**reboot**
sieht nur Partitionen mit FAT32.
Für andere gibt es
**-f**.

# SIEHE AUCH

[df](df.md),
[service](service.md)

Retro-DOS - 1. Januar 2027
