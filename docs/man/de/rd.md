<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/rd.md)

# NAME

**rd**,
**rmdir** - ein leeres Verzeichnis löschen

# ÜBERSICHT

**rd**
*pfad*

# BESCHREIBUNG

**rd**
ist ein Befehl von COMMAND.COM.
Er löscht das Verzeichnis
*pfad*.
Es muss leer sein und darf nicht das aktuelle Verzeichnis seines Laufwerks sein.

# BEISPIELE

	del c:\alt\*.*

	rd c:\alt

# GRENZEN

Auch versteckte Dateien zählen, aber
[dir](dir.md)
zeigt sie nicht.
Oft stammen sie von macOS.
[nc](nc.md)
kann versteckte Dateien zeigen.

# SIEHE AUCH

[cd](cd.md),
[del](del.md),
[md](md.md)

Retro-DOS - 31. Dezember 2026
