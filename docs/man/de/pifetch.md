<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/pifetch.md)

# NAME

**pifetch** - zeigen, was für ein Computer das ist

# ÜBERSICHT

**pifetch**
\[**-n**]

# BESCHREIBUNG

**pifetch**
zeigt die wichtigsten Daten des Computers neben einem Logo:

System

> Name und Version des Systems.

Modell

> Welcher Raspberry Pi das ist und die Revision seiner Platine.

Prozessor, Kerne

> Der Chip und der Typ seiner Kerne, wie viele es gibt und wie viele Retro-DOS
> benutzt.

Takt

> Wie schnell der Prozessor in diesem Moment läuft.
> Könnte er schneller laufen, steht der höchste Takt dabei.

Temperatur

> Temperatur des Prozessors.

Speicher

> Größe des ganzen Speichers und wie viel vom Teil für große Programme frei ist.

Bildschirm

> Größe des Bildes in Pixeln.
> Die Zeile fehlt, wenn es keinen Bildschirm gibt.

Laufzeit

> Zeit seit dem Einschalten.

Netzwerk

> IP-Adresse und Geschwindigkeit des Netzwerkadapters.

Laufwerk

> Datenträger, belegter Platz und Größe jedes Laufwerks.

Werte, die der Computer nicht nennt, fehlen.

# OPTIONEN

**-n**

> Ohne das Logo.

# RÜCKGABEWERT

0

> Alles in Ordnung.

1

> Der Kernel ist älter als dieses Programm.

2

> Eine Option ist falsch.

# BEISPIELE

	pifetch

	pifetch -n > d:\pi.txt

# EINSCHRÄNKUNGEN

Farben erscheinen nur auf dem Bildschirm, nicht in Dateien und Pipes.

# SIEHE AUCH

[df](df.md),
[dmesg](dmesg.md),
[ipconfig](ipconfig.md),
[lspci](lspci.md),
[lsusb](lsusb.md)

Retro-DOS - 31. Dezember 2026
