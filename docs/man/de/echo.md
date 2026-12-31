<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/echo.md)

# NAME

**echo** - einen Text zeigen oder die Anzeige der Befehle schalten

# ÜBERSICHT

**echo**
\[*text*]  
**echo**
**on**  
**echo**
**off**

# BESCHREIBUNG

**echo**
ist ein Befehl von COMMAND.COM.
Er zeigt den
*text*.
Ohne
*text*
sagt er, ob Befehle angezeigt werden.

Batch-Dateien zeigen jeden Befehl, bevor sie ihn ausführen.
Nach
**echo**
**off**
tun sie das nicht mehr.
Endet die Batch-Datei, gilt wieder der alte Zustand.
Ein einzelner Befehl wird nicht angezeigt, wenn
`@`
davor steht.

**echo**
mit einem Punkt direkt dahinter gibt eine leere Zeile aus.

# BEISPIELE

Der übliche Anfang einer Batch-Datei:

	@echo off

	echo Hallo %1

	echo.

Eine Zeile in eine Datei schreiben und eine weitere anhängen:

	echo erste Zeile > notiz.txt

	echo zweite Zeile >> notiz.txt

# SIEHE AUCH

[command](command.md),
[pause](pause.md),
[rem](rem.md)

Retro-DOS - 31. Dezember 2026
