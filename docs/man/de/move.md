<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/move.md)

# NAME

**move** - Dateien und Verzeichnisse verschieben

# ÜBERSICHT

**move**
*quelle* *ziel*

# BESCHREIBUNG

**move**
ist ein Befehl von COMMAND.COM.
Er verschiebt die Datei oder das Verzeichnis
*quelle*.
Ist das
*ziel*
ein Verzeichnis, bleibt der Name dort gleich.
Sonst ist das
*ziel*
der neue Name.

Die
*quelle*
kann
`*`
und
`?`
enthalten, dann verschiebt
**move**
die passenden Dateien, aber keine Verzeichnisse, und das
*ziel*
muss ein Verzeichnis sein.
Gibt es eine Datei schon, fragt
**move**
nach: Ja, Nein oder Alle.

# BEISPIELE

	move *.txt c:\texte

	move c:\alt c:\archiv\alt

# GRENZEN

Verzeichnisse lassen sich nur innerhalb eines Laufwerks verschieben.

# SIEHE AUCH

[copy](copy.md),
[ren](ren.md)

Retro-DOS - 31. Dezember 2026
