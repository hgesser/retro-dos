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

**-g0**

> Namen und Zeilen für die Meldung nach einem Absturz weglassen.
> Die Datei wird dadurch kleiner.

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
> *keys.c*
> (Codes der Tasten),
> *list.c*
> (ein Verzeichnis),
> *crash.c*
> (typische Fehler),
> *web.c*
> (Netzwerk),
> *twocores.c*
> (zweiter Kern),
> *fork.c*
> (zwei Prozesse und eine Pipe),
> *draw.c*
> (Grafik und Maus) und
> *makelib.bat*
> (eine Bibliothek).
> Das
> *makefile*
> baut sie mit
> [make](make.md).

# ABSTÜRZE

Stürzt ein Programm ab, zeigt Retro-DOS Funktion und Zeile, und darunter, wer sie aufgerufen hat:

	*** crash.com crashed: reading from address 0x0, a null pointer

	    in boss_of(), crash.c line 15

	    called from main(), crash.c line 36

Funktionen der C-Bibliothek haben keine Zeile, sieh dir also die erste eigene an.
Ist der Stack voll
('`the stack is full`'),
ruft sich meist eine Funktion endlos selbst auf.
Braucht ein Programm wirklich mehr als 128 KB Stack, definiere eine globale Variable:

	unsigned \_stklen = 0x100000;

Eine ganze Zahl durch 0 zu teilen ist auf diesem Prozessor kein Absturz, das Ergebnis ist 0.

# RÜCKGABEWERT

0, wenn alles geklappt hat, 1 nach einem Fehler.

# BEISPIELE

> tcc hello.c

> tcc calc.c parser.c -o rechner.com

Eine Bibliothek erzeugen und verwenden:

> tcc -c shapes.c

> tcc -ar rcs libshapes.a shapes.o

> tcc useshape.c -L. -lshapes

Code nur für ein System:

> \#ifdef \_\_RETRODOS\_\_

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
