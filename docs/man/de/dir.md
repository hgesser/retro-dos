<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/dir.md)

# NAME

**dir** - Dateien eines Verzeichnisses auflisten

# ÜBERSICHT

**dir**
\[**/w**]
\[**/x**]
\[*pfad*]

# BESCHREIBUNG

**dir**
ist ein Befehl von COMMAND.COM.
Er zeigt Datum, Uhrzeit, Größe und Namen aller Dateien eines Verzeichnisses und
am Ende ihre Anzahl und den freien Platz des Laufwerks.
Bei Verzeichnissen steht
`<DIR>`
statt der Größe.

Der
*pfad*
kann ein Laufwerk, ein Verzeichnis oder ein Dateiname sein.
Ohne ihn zeigt
**dir**
das aktuelle Verzeichnis.
In einem Dateinamen steht
`*`
für beliebig viele Zeichen und
`?`
für ein einzelnes.
Ein Name ohne Punkt findet auch Dateien mit einer Endung:
`dir hallo`
zeigt
*hallo.com*
und
*hallo.txt*.
Namen mit Leerzeichen gehören in Anführungszeichen.

Die Dateien erscheinen in der Reihenfolge, in der sie gespeichert sind, also
nicht sortiert.
Versteckte Dateien werden nicht gezeigt.
Auf dem Bildschirm haben Verzeichnisse, Programme und Batch-Dateien eigene
Farben.

# OPTIONEN

**/w**

> Nur die Namen zeigen, in mehreren Spalten.
> Verzeichnisse stehen in eckigen Klammern.

**/x**

> Zu jeder Datei auch den kurzen Namen zeigen, etwa
> *LANGER~1.TXT*.
> Programme für MS-DOS sehen nur diese Namen.

# BEISPIELE

Alle Textdateien auf Laufwerk C: zeigen:

	dir c:\*.txt

Die Programme von Retro-DOS seitenweise zeigen:

	dir a:\dos | more

Die Liste eines Verzeichnisses in einer Datei speichern:

	dir "c:\meine dateien" > liste.txt

# SIEHE AUCH

[more](more.md),
[sort](sort.md)

Retro-DOS - 31. Dezember 2026
