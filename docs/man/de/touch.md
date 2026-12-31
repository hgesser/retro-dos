<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/touch.md)

# NAME

**touch** - die Zeit von Dateien setzen oder leere anlegen

# ÜBERSICHT

**touch**
\[**-c**]
*datei ...*

# BESCHREIBUNG

**touch**
setzt Datum und Uhrzeit jeder
*datei*
auf jetzt.
Gibt es eine
*datei*
nicht, legt es eine leere an.
Die Namen können
`*`
und
`?`
enthalten, dann ändert
**touch**
nur vorhandene Dateien.

# OPTIONEN

**-c**

> Fehlende Dateien nicht anlegen.

# RÜCKGABEWERT

0

> Alles hat geklappt.

1

> Mindestens eine Datei ließ sich nicht ändern, oder es war keine angegeben.

# BEISPIELE

	touch neu.txt

	touch -c *.txt

# SIEHE AUCH

[copy](copy.md),
[date](date.md),
[dir](dir.md)

Retro-DOS - 31. Dezember 2026
