<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/ctest.md)

# NAME

**ctest** - die C-Bibliothek testen

# ÜBERSICHT

**ctest**
\[*parameter*]  
**ctest**
**/i** | **/keys**

# BESCHREIBUNG

**ctest**
ist für Entwickler gedacht.
Es zeigt seine
*parameter*
und die Variable
`PATH`
so, wie ein Programm sie bekommt, und prüft dann Funktionen der C-Bibliothek:
Zahlen, Texte, Speicher, Dateien, Zeit und Sprachen.
Danach startet es sich ein zweites Mal auf dem zweiten Kern des Prozessors, und beide
arbeiten gleichzeitig mit Dateien und Speicher.
Am Ende nennt es die Zahl der Prüfungen und Fehler.

# OPTIONEN

**/i**

> Nur nach einem Namen fragen, um die Tastatur zu testen.

**/keys**

> Zeigen, was Programme aus Unix von der Tastatur lesen: drei Tasten, Strg-C als Taste, eine
> verborgene Zeile, danach fünfmal Strg-C drücken und vor dem letzten Mal Enter.

# RÜCKGABEWERT

0

> Alle Prüfungen waren erfolgreich.

1

> Es gab Fehler.

# BEISPIELE

	ctest eins "zwei W"orter"

# SIEHE AUCH

[hello](hello.md)

Retro-DOS - 31. Dezember 2026
