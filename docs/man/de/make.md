<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/make.md)

# NAME

**make** - Programme aus mehreren Dateien bauen

# ÜBERSICHT

**make**
\[**-eiknpqrstS**]
\[**-C** *verzeichnis*]
\[**-f** *datei*]
\[*makro*=*wert*]
\[*ziel ...*]

# BESCHREIBUNG

**make**
liest in der Datei
*makefile*,
woraus ein Programm besteht.
Es vergleicht die Zeiten der Dateien und baut nur neu, was älter ist als seine Quellen.
Ohne
*ziel*
baut es das erste in der Datei.

Eine Regel nennt das Ziel, einen Doppelpunkt und die Dateien, die es braucht.
Darunter stehen die Befehle, jede Zeile beginnt mit einem Tabulator:

	calc.com: calc.o parser.o

	    tcc calc.o parser.o -o calc.com

Wie aus
*name.c*
die Dateien
*name.o*
und
*name.com*
entstehen, weiß
**make**
schon.
Schlägt ein Befehl fehl, hört
**make**
auf.

Das gilt auch für Strg-C.
Das Ziel, das noch nicht fertig war, wird dabei gelöscht.

# OPTIONEN

**-C** *verzeichnis*

> Zuerst in dieses Verzeichnis wechseln.

**-f** *datei*

> Diese Datei statt
> *makefile*
> lesen.

**-i**

> Nach Fehlern weitermachen.

**-k**

> Nach einem Fehler noch bauen, was nicht davon abhängt.

**-n**

> Die Befehle nur zeigen.

**-p**

> Alle Makros und Regeln zeigen, auch die eingebauten.

**-r**

> Die eingebauten Regeln nicht verwenden.

**-s**

> Die Befehle nicht zeigen.

**-t**

> Nichts bauen, nur die Zeit der Ziele auf jetzt setzen.

**-h**

> Alle Optionen zeigen.

# MAKROS

`$(NAME)`
fügt den Wert eines Makros ein.
Ein
*makro*
aus der Befehlszeile ersetzt das in der Datei.

`CC`, `AR`

> Der Compiler
> `tcc`
> und
> `tcc -ar`
> für Bibliotheken.

`CFLAGS`, `LDFLAGS`

> Optionen für das Übersetzen und für das Erzeugen des Programms, zunächst leer.

`LDLIBS`

> Bibliotheken, zum Beispiel
> `-lshapes`.

`EXE`

> Die Endung
> *.com*.
> Anderswo ist das Makro leer, deshalb ist
> `calc$(EXE)`
> auf jedem System richtig.

`$@`, `$<`, `$^`

> Das Ziel, die erste und alle Dateien, die es braucht.

# BEFEHLE

Vor einem Befehl bedeutet
`@`,
dass er nicht gezeigt wird, und
`-`,
dass seine Fehler egal sind.
`a && b`
führt
`b`
nur aus, wenn
`a`
geklappt hat.

Alle Programme und die Befehle von COMMAND.COM sind möglich.
Damit Makefiles aus Unix funktionieren, kennt
**make**
selbst
`rm`,
`cp`,
`mv`,
`mkdir`,
`cd`,
`echo`
und
`true`.
`cd`
gilt nur für seine eigene Zeile.

# RÜCKGABEWERT

0, wenn alles geklappt hat, 2 nach einem Fehler, 255 nach Strg-C.

# BEISPIELE

	make

	make calc.com

	make clean

	make -n CFLAGS=-Wall

Das
*makefile*
der Beispiele zeigt Programme aus einer und aus mehreren Dateien und eine Bibliothek:

	edit a:\dos\devel\examples\makefile

# GRENZEN

Die Zeiten von Dateien sind auf zwei Sekunden genau.
Eine Änderung so kurz nach dem Bauen fällt nicht auf.

Ohne Netzwerk stellst du die Uhr mit
`date`.
**make**
meldet, wenn eine Datei aus der Zukunft ist.

COMMAND.COM kann nur Zeilen mit bis zu 250 Zeichen ausführen.
Für Programme ohne
`<`,
`>`
und
|
gibt es diese Grenze nicht.

Funktionen von GNU make wie
`$(wildcard)`
und Regeln mit
`%`
fehlen, und
**-j**
hat keine Wirkung.
**make**
kann sich selbst aufrufen, es können aber nur acht Programme gleichzeitig aktiv sein.

# SIEHE AUCH

[devel](devel.md),
[tcc](tcc.md),
[touch](touch.md)

Retro-DOS - 1. Januar 2027
