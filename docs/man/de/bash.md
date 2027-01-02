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

## Tasten

Hoch, Runter

> Frühere Zeilen.

Bild auf, Bild ab

> Frühere Zeilen, die so anfangen wie diese.

Strg-R

> In früheren Zeilen suchen, noch einmal für die nächste.

Tab

> Namen von Programmen, Dateien und Variablen ergänzen, soweit alle übereinstimmen, und sie
> anzeigen.
> Danach geht Tab sie einzeln durch, Umschalt+Tab zurück.

Strg+Links, Strg+Rechts

> Ein Wort zurück oder vor.

Strg-W, Strg-K

> Das Wort vor dem Cursor löschen, oder alles dahinter.
> Strg-Y fügt es wieder ein.

Esc

> Die Zeile löschen.

Strg-X Strg-E

> Die Zeile in
> [vim](vim.md)
> bearbeiten.

Strg-L

> Den Bildschirm löschen.

**!!**
ist der letzte Befehl,
**!$**
sein letztes Wort, und
**history**
zeigt alle.
**exit**
hebt die Zeilen für das nächste Mal auf, Ausschalten nicht.
**history -a**
schreibt sie sofort.
Eine Zeile, die mit einem Leerzeichen beginnt, wird nicht aufgehoben, ebenso eine, die nur
die vorige wiederholt.
`HISTCONTROL=`
in
*.bashrc*
ändert das.

Andere Tasten lassen sich in
*.inputrc*
einstellen, und
**bind -p**
nennt alle.
**set -o vi**
wechselt zu den Tasten von vi.
**complete**
legt fest, was Tab bei einem Befehl vorschlägt.

## Unterschiede zu Linux

Es läuft immer nur ein Programm.

Bei
`a` | `b`
läuft das erste Programm bis zu seinem Ende, dann startet das zweite.

`&`
am Ende eines Befehls schickt ihn nicht in den Hintergrund, sondern wartet auf ihn.

`<(befehl)`
führt den Befehl zuerst ganz aus.
Seine Ausgabe kommt in eine vorübergehende Datei, und das andere Programm bekommt ihren Namen.
Der Befehl in
`>(befehl)`
läuft, wenn das andere alles geschrieben hat.
**bash**
löscht diese Dateien selbst.
Sie liegen in
*a:&#92;*
oder in dem Verzeichnis aus
`TMPDIR`.

Es gibt kein
**jobs**, **fg**
und
**bg**.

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

*.bash\_history*

> Die früheren Zeilen, im selben Verzeichnis.

*a:&#92;dos&#92;etc&#92;inputrc*

> Die üblichen Tasten.

*.inputrc*

> Eigene Tasten, im Verzeichnis
> `HOME`.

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
