<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/del.md)

# NAME

**del**,
**erase** - Dateien löschen

# ÜBERSICHT

**del**
*datei*

# BESCHREIBUNG

**del**
ist ein Befehl von COMMAND.COM.
Er löscht die
*datei*.
Der Name kann
`*`
und
`?`
enthalten.
Ein Verzeichnis bedeutet alle Dateien darin.

Würden alle Dateien eines Verzeichnisses gelöscht, fragt
**del**
vorher nach.
In allen anderen Fällen fragt es nicht.

Eine gelöschte Datei lässt sich nicht zurückholen.

# BEISPIELE

	del brief.txt

	del c:\temp\*.bak

# GRENZEN

**del**
überspringt versteckte Dateien und Verzeichnisse.
Ein Verzeichnis löschst du mit
[rd](rd.md).

# SIEHE AUCH

[rd](rd.md)

Retro-DOS - 31. Dezember 2026
