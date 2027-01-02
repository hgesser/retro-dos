<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/bash.md)

# NAME

**bash** - Kommandozeile und Skripte wie unter Unix

# SYNTAX

**bash**
\[*skript* \[*parameter*]]
**bash**
**-c** *befehle*

# BESCHREIBUNG

**bash**
ist die Shell von Linux.
Ohne Parameter liest sie Befehle von der Tastatur, bis
**exit**
kommt.
Sie führt auch Skripte aus:
Variablen, Schleifen, Funktionen, Felder, Muster und Rechnungen funktionieren wie unter
Linux.
Sie liegt in
*a:&#92;dos&#92;unix*
und ist immer englisch.

## Pfade

Der umgekehrte Schrägstrich schützt in der
**bash**
Zeichen, deshalb stehen Pfade mit normalem Schrägstrich:
`a:/dos`.
In
`PATH`
trennen
`;`
und
`:`
die Verzeichnisse.
Andere Programme bekommen die Variable in der Form von DOS.

## Befehle

Jedes Programm lässt sich starten, auch ohne
*.com*,
*.exe*
oder
*.bat*.
Eine Datei ist ein Skript, wenn ihre erste Zeile mit
`#!`
beginnt.

An der Tastatur gibt es auch
**dir**, **copy**, **move**, **ren**, **del**, **md**, **rd**
und
**cls**
von COMMAND.COM.
In Skripten fehlen sie.

**ls**, **cp**, **grep**, **sed**
und viele andere Kommandos aus Unix gehören zu
[busybox](busybox.md).
Die
**bash**
findet sie vor denen aus DOS,
**sort**
und
**find**
sind also die aus Unix.
**command /c sort**
startet das aus DOS, ebenso Batch-Dateien.

## Unterschiede zu Linux

Es läuft immer nur ein Programm.

Bei
`a` | `b`
läuft das erste Programm bis zu seinem Ende, dann startet das zweite.

`&`
am Ende eines Befehls schickt ihn nicht in den Hintergrund, sondern wartet auf ihn.

Es gibt kein
**jobs**, **fg**, **bg**,
keinen Verlauf mit
**!**,
kein Ergänzen mit Tab und kein
`<(befehl)`.

Zeilen in Dateien enden wie unter DOS.
**bash**
liest beide Arten und überliest das Zeichen &#92;r.

Programme bekommen höchstens 4096 Zeichen an Variablen.

# OPTIONEN

**-c** *befehle*

> Diese Befehle ausführen und enden.

**-n**

> Das Skript nur auf Fehler prüfen.

**-x**

> Jeden Befehl zeigen, bevor er ausgeführt wird.

**-e**

> Nach dem ersten Befehl enden, der scheitert.

**--version**

> Die Version zeigen.

# DATEIEN

*a:&#92;dos&#92;etc&#92;bash.bashrc*

> Wird beim Start gelesen, wenn die Befehle von der Tastatur kommen.

*.bashrc*

> Danach, im Verzeichnis
> `HOME`.
> Ohne diese Variable ist es
> *c:/*,
> *d:/*
> oder
> *a:/*,
> das erste, das es gibt.

# RÜCKGABEWERT

Der des letzten Befehls oder der von
**exit**.

# BEISPIELE

Bis drei zählen:

	for i in 1 2 3; do echo $i; done

Ein Befehl aus COMMAND.COM heraus:

	bash -c "echo $((6 * 7))"

**help**
nennt alle Befehle in der
**bash**,
**help for**
erklärt einen.

# SIEHE AUCH

[busybox](busybox.md),
[command](command.md),
[path](path.md),
[vim](vim.md)

Retro-DOS - 2. Januar 2027
