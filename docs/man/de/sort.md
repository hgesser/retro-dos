<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/sort.md)

# NAME

**sort** - Textzeilen sortieren

# ÜBERSICHT

**sort**
\[**/r**]
\[**/+**&zwnj;*n*]
\[*datei*]

# BESCHREIBUNG

**sort**
liest alle Zeilen der
*datei*,
sortiert sie und gibt sie aus.
Ohne
*datei*
liest es seine Eingabe, arbeitet also auch hinter einer Pipe.
Die Datei selbst ändert sich nicht.

Groß- und Kleinschreibung spielt keine Rolle, und Umlaute stehen bei ihren
Grundbuchstaben.
Zahlen werden wie Text sortiert,
`10`
kommt also vor
`9`.
Gleiche Zeilen behalten ihre Reihenfolge.

# OPTIONEN

**/r**

> Umgekehrt sortieren.

**/+**&zwnj;*n*

> Die Zeilen erst ab Spalte
> *n*
> vergleichen.
> Die erste Spalte ist 1.

# RÜCKGABEWERT

Batch-Dateien können diese Werte mit
`if errorlevel`
prüfen:

0

> Alles wurde sortiert.

2

> Die Datei lässt sich nicht öffnen, der Text ist zu groß oder eine Option ist
> falsch.

# BEISPIELE

Eine Liste sortieren und das Ergebnis speichern:

	sort liste.txt > sortiert.txt

Ein Verzeichnis nach Namen sortiert zeigen.
Die Namen beginnen in Spalte 35:

	dir | sort /+35

# GRENZEN

Der Text darf bis zu 1 MB groß sein und 32.768 Zeilen haben.

# SIEHE AUCH

[dir](dir.md),
[find](find.md),
[more](more.md)

Retro-DOS - 31. Dezember 2026
