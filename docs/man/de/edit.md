<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/edit.md)

# NAME

**edit** - Textdateien bearbeiten

# ÜBERSICHT

**edit**
\[**/b**]
\[**/i**]
\[**/r**]
\[*datei ...*]

# BESCHREIBUNG

**edit**
ist der Texteditor von FreeDOS.
Er öffnet jede
*datei*
in einem eigenen Fenster.
Gibt es eine
*datei*
nicht, legt
**edit**
sie beim Speichern an.
Die Namen können
`*`
und
`?`
enthalten.

Alt mit einem Buchstaben öffnet ein Menü, zum Beispiel Alt-F das für die
Dateien.
In den Menüs gibt es auch Suchen und Ersetzen.
**edit**
ist immer englisch.

# OPTIONEN

**/b**

> Schwarz-weiß.

**/i**

> Umgekehrte Farben.

**/r**

> Alle Dateien nur zum Lesen öffnen.

**/?**

> Die Optionen zeigen.

# TASTEN

F1

> Hilfe.

F10

> Zum Menü gehen.

Strg-O, Strg-S

> Eine Datei öffnen oder speichern.

Umschalt mit Pfeiltasten

> Text markieren.

Strg-X, Strg-C, Strg-V

> Ausschneiden, kopieren oder einfügen.

Strg-Z

> Gelöschten Text zurückholen.

Strg-F, F3

> Suchen, weitersuchen.

Alt-F6

> Nächstes Fenster.

Alt-X

> Beenden.

# BEISPIELE

	edit a:\autoexec.bat

	edit *.txt

# GRENZEN

Eine Datei darf höchstens 300.000 Byte groß sein.
Umlaute werden im Zeichensatz 437 von DOS gespeichert, nicht in UTF-8.
Eine Maus geht nicht.

# SIEHE AUCH

[more](more.md),
[nc](nc.md),
[type](type.md)

Retro-DOS - 31. Dezember 2026
