<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/path.md)

# NAME

**path** - die Verzeichnisse mit Programmen zeigen oder festlegen

# ÜBERSICHT

**path**
\[*verzeichnisse*]  
**path**
;

# BESCHREIBUNG

**path**
ist ein Befehl von COMMAND.COM.
Er legt fest, in welchen
*verzeichnisse*
COMMAND.COM nach Programmen und Batch-Dateien sucht, die nicht im aktuellen
Verzeichnis liegen.
Dazwischen steht ein Semikolon.
Ohne
*verzeichnisse*
zeigt er die Einstellung, mit einem einzelnen Semikolon löscht er sie.

Die Einstellung steht in der Variablen
`PATH`.
Damit sie bleibt, schreibe den Befehl in
*a:&#92;autoexec.bat*.

# BEISPIELE

	path a:\dos;c:\tools

In einer Batch-Datei ein Verzeichnis ergänzen:

	path %PATH%;c:\spiele

# SIEHE AUCH

[command](command.md),
[set](set.md)

Retro-DOS - 31. Dezember 2026
