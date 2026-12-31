<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/more.md)

# NAME

**more** - Text seitenweise zeigen

# ÜBERSICHT

**more**
\[*datei*]

# BESCHREIBUNG

**more**
zeigt die Textdatei
*datei*
und wartet nach jeder Seite.
Ohne
*datei*
liest es seine Eingabe, arbeitet also auch hinter einer Pipe.

# TASTEN

Enter

> Nächste Zeile.

q, Esc

> Beenden.

Jede andere Taste

> Nächste Seite.

# BEISPIELE

	more a:\autoexec.bat

	dir a:\dos | more

# GRENZEN

**more**
kann nicht zurückblättern oder suchen, dafür gibt es
[less](less.md).

# SIEHE AUCH

[find](find.md),
[less](less.md),
[type](type.md)

Retro-DOS - 31. Dezember 2026
