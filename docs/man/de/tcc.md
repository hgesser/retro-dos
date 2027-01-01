<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/tcc.md)

# NAME

**tcc** - C-Programme übersetzen

# ÜBERSICHT

**tcc**
\[*optionen*]
*datei ...*
**tcc**
**-ar**
\[**rcstvx**]
*bibliothek*
\[*datei ...*]

# BESCHREIBUNG

**tcc**
macht aus Quelltext in C ein Programm.
Ohne
**-o**
bekommt es den Namen der ersten
*datei*
mit der Endung
*.com*,
im aktuellen Verzeichnis.
Mehrere Dateien ergeben ein gemeinsames Programm.
Auch Objektdateien
(*.o*)
und Bibliotheken
(*.a*)
sind erlaubt.

Laufwerk A: vergisst Änderungen, arbeite deshalb auf einem anderen.
[devel](devel.md)
bereitet es vor.

Fehler erscheinen mit Datei und Zeile.
Die Meldungen sind immer englisch.

# OPTIONEN

**-o** *datei*

> Name des Ergebnisses.

**-c**

> Nur übersetzen, kein Programm erzeugen.
> Das Ergebnis ist eine Objektdatei.

**-Wall**

> Mehr Warnungen zeigen.

**-D**&zwnj;*name*=*wert*

> Ein Makro definieren.

**-I**&zwnj;*verzeichnis*

> Auch dort nach Headern suchen.

**-L**&zwnj;*verzeichnis*

> Auch dort nach Bibliotheken suchen.

**-l**&zwnj;*name*

> Die Bibliothek
> *libname.a*
> verwenden.
> Sie gehört hinter die Dateien, die sie brauchen.

**-E**

> Nur zeigen, was der Präprozessor aus der Datei macht.

**-v**

> Version und Dateien zeigen.

**-ar** **rcs** *bibliothek* *datei ...*

> Aus Objektdateien eine Bibliothek erzeugen.
> **t**
> zeigt ihren Inhalt,
> **x**
> packt ihn aus.

**-h**, **-hh**

> Alle Optionen zeigen.

# UMGEBUNG

`CPATH`

> Weitere Verzeichnisse mit Headern, durch Semikolon getrennt.

`LIBRARY_PATH`

> Weitere Verzeichnisse mit Bibliotheken.

# DATEIEN

*a:&#92;dos&#92;devel&#92;include*

> Header der C-Bibliothek.
> *bdos.h*
> enthält die Funktionen des Systems,
> *screen.h*,
> *keyboard.h*
> und
> *video.h*
> die für Bildschirm, Tastatur, Grafik und Maus.

*a:&#92;dos&#92;devel&#92;lib*

> Die C-Bibliothek.
> Sie wird immer verwendet.

*a:&#92;dos&#92;devel&#92;examples*

> Beispiele:
> *hello.c*,
> *system.c*
> (ein Quelltext für mehrere Systeme),
> *calc.c*
> mit
> *parser.c*
> (mehrere Dateien),
> *snake.c*
> (Farben und Tasten),
> *draw.c*
> (Grafik und Maus) und
> *makelib.bat*
> (eine Bibliothek).
> Das
> *makefile*
> baut sie mit
> [make](make.md).

# RÜCKGABEWERT

0, wenn alles geklappt hat, 1 nach einem Fehler.

# BEISPIELE

	tcc hello.c

	tcc calc.c parser.c -o rechner.com

Eine Bibliothek erzeugen und verwenden:

	tcc -c shapes.c

	tcc -ar rcs libshapes.a shapes.o

	tcc useshape.c -L. -lshapes

Code nur für ein System:

	#ifdef __RETRODOS__

Dieses Makro ist hier immer definiert,
`__TINYC__`
verrät, dass
**tcc**
der Compiler ist.

# GRENZEN

Die Programme sind größer und langsamer als die von GCC, weil
**tcc**
kaum optimiert.
Es gibt keine dynamischen Bibliotheken, keinen Debugger und kein
**-run**.

Der Standard ist C23, es fehlen aber
`constexpr`
und
`#embed`.

Quelltexte dürfen UTF-8 oder die Zeichen von DOS (CP437) enthalten.
Im Programm werden daraus die von CP437.

# SIEHE AUCH

[devel](devel.md),
[edit](edit.md),
[make](make.md)

Retro-DOS - 1. Januar 2027
