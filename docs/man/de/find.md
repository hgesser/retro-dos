<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/find.md)

# NAME

**find** - Zeilen finden, die einen Text enthalten

# ÜBERSICHT

**find**
\[**/v**]
\[**/c**]
\[**/n**]
\[**/i**]
&#34;*text*&#34;
\[*datei ...*]

# BESCHREIBUNG

**find**
zeigt alle Zeilen der Dateien, die den
*text*
enthalten.
Ohne
*datei*
liest es seine Eingabe, arbeitet also auch hinter einer Pipe.
Der
*text*
braucht nur dann Anführungszeichen, wenn er Leerzeichen enthält.

# OPTIONEN

**/v**

> Die Zeilen zeigen, die den
> *text*
> nicht enthalten.

**/c**

> Die Zeilen nur zählen.

**/n**

> Die Nummer jeder Zeile zeigen.

**/i**

> Groß- und Kleinschreibung ignorieren.

# RÜCKGABEWERT

0

> Der
> *text*
> wurde gefunden.

1

> Der
> *text*
> wurde nicht gefunden.

2

> Eine Option ist falsch, oder eine Datei lässt sich nicht lesen.

# BEISPIELE

	find /i "fehler" log.txt

	dir a:\dos | find ".com"

Die Zeilen ohne ein bestimmtes Zeichen zählen:

	type liste.txt | find /v /c "#"

# GRENZEN

Die Optionen stehen am Anfang, mit Leerzeichen dazwischen.
Die Namen der Dateien dürfen weder
`*`
noch
`?`
enthalten.

# SIEHE AUCH

[more](more.md),
[sort](sort.md)

Retro-DOS - 31. Dezember 2026
