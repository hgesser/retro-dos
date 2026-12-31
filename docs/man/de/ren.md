<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/ren.md)

# NAME

**ren**,
**rename** - Dateien und Verzeichnisse umbenennen

# ÜBERSICHT

**ren**
*alt* *neu*

# BESCHREIBUNG

**ren**
ist ein Befehl von COMMAND.COM.
Er gibt einer Datei oder einem Verzeichnis einen neuen Namen im selben
Verzeichnis.
Der Name
*neu*
darf keinen Pfad enthalten.

Mit
`*`
und
`?`
kannst du mehrere Dateien auf einmal umbenennen.
In
*neu*
steht
`*`
für den Rest des alten und
`?`
für ein einzelnes Zeichen davon.
Die Teile vor und nach dem letzten Punkt werden getrennt behandelt.
Verzeichnisse werden nur ohne diese Zeichen umbenannt.

# BEISPIELE

	ren brief.txt alt.txt

	ren c:\texte\*.txt *.bak

# SIEHE AUCH

[move](move.md)

Retro-DOS - 31. Dezember 2026
