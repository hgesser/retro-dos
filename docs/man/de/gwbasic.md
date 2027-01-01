<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/gwbasic.md)

# NAME

**gwbasic** - Programme in BASIC schreiben und ausführen

# ÜBERSICHT

**gwbasic**
\[**-f**]
\[**--lpt** *datei*]
\[*programm*]

# BESCHREIBUNG

**gwbasic**
ist ein Interpreter für GW-BASIC, das BASIC alter PCs.
Mit
*programm*
führt es diese Datei aus, die Endung
*.bas*
darf fehlen.
Ohne wartet es auf deine Eingabe.

Zeilen mit einer Nummer davor werden Teil des Programms, andere werden sofort
ausgeführt.
Die wichtigsten Befehle:

`LIST`

> Das Programm zeigen.

`RUN`

> Das Programm starten.

`NEW`

> Das Programm im Speicher löschen.

`LOAD "name"`

> Ein Programm laden.

`SAVE "name"`

> Das Programm speichern.

`FILES`

> Die Dateien des Verzeichnisses zeigen.

`SYSTEM`

> Beenden.

`SCREEN 1`
ist Grafik mit 320 x 200 Punkten in 4 Farben,
`SCREEN 2`
mit 640 x 200 in 2 Farben.
**gwbasic**
ist immer englisch.

Geht die Ausgabe in eine Datei oder eine Pipe, gibt es keinen BASIC-Bildschirm.
**gwbasic**
schreibt dann nur den Text, ohne Farben, und endet mit dem Programm.

# OPTIONEN

**-f**

> Den ganzen Bildschirm statt 25 Zeilen benutzen.

**--lpt** *datei*

> Datei für die Ausgabe von
> `LPRINT`,
> sonst
> *LPT1.TXT*.

**-h**

> Die Optionen zeigen.

# TASTEN

F1 bis F10

> Häufige Befehle, F2 ist
> `RUN`.

Enter

> Die ganze Zeile unter dem Cursor übernehmen.
> So kannst du auch Zeilen ändern, die schon auf dem Bildschirm stehen.

Strg-C

> Das Programm anhalten, aber in BASIC bleiben.

# DATEIEN

*a:&#92;dos&#92;\*.bas*

> Beispiele: Grafik, Kurven und ein Ratespiel.

# BEISPIELE

	gwbasic a:\dos\grafik

	gwbasic liste > liste.txt

Ein kleines Programm:

	10 FOR I = 1 TO 10

	20 PRINT I, I * I

	30 NEXT

	RUN

# GRENZEN

Es gibt keinen Ton, und
`PAINT`
kennt keine Muster.

# SIEHE AUCH

[edit](edit.md),
[paint](paint.md)

Retro-DOS - 31. Dezember 2026
