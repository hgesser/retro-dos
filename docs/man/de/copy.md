<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/copy.md)

# NAME

**copy** - Dateien kopieren

# ÜBERSICHT

**copy**
*quelle*
\[*ziel*]

# BESCHREIBUNG

**copy**
ist ein Befehl von COMMAND.COM.
Er kopiert die Datei
*quelle*
nach
*ziel*.
Ist das
*ziel*
ein Verzeichnis, bekommt die Kopie dort denselben Namen.
Ohne
*ziel*
landet die Kopie im aktuellen Verzeichnis.

Die
*quelle*
kann
`*`
und
`?`
enthalten.
Ein Verzeichnis als
*quelle*
bedeutet alle Dateien darin.
Bei mehreren Dateien muss das
*ziel*
ein Verzeichnis sein.

Gibt es eine Datei schon, fragt
**copy**
nach: Ja, Nein oder Alle.
Die Kopie behält Datum und Uhrzeit des Originals.

Als
*quelle*
ist
`con`
die Tastatur: Was du tippst, landet in der Datei, bis du Strg-Z eingibst.
Als
*ziel*
ist
`con`
der Bildschirm.

# BEISPIELE

	copy brief.txt c:\sicher

	copy a:\dos\*.com c:\tools

	copy con notiz.txt

# GRENZEN

**copy**
kopiert keine Unterverzeichnisse und überspringt versteckte Dateien.
Ganze Verzeichnisse kannst du mit
[tar](tar.md)
packen oder mit
[nc](nc.md)
kopieren.

# SIEHE AUCH

[del](del.md),
[move](move.md),
[ren](ren.md)

Retro-DOS - 31. Dezember 2026
