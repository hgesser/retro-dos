<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/type.md)

# NAME

**type** - eine Textdatei zeigen

# ÜBERSICHT

**type**
*datei*

# BESCHREIBUNG

**type**
ist ein Befehl von COMMAND.COM.
Er zeigt den Inhalt der Textdatei
*datei*.
Strg-C bricht die Ausgabe ab.
Lange Texte zeigen
[less](less.md)
und
[more](more.md)
seitenweise.

# BEISPIELE

	type a:\autoexec.bat

	type liste.txt | sort

# GRENZEN

**type**
hört beim Zeichen Strg-Z auf, das in alten Textdateien das Ende markiert.
Umlaute und andere Sonderzeichen stimmen nur im Zeichensatz 437 von DOS, nicht
in UTF-8.
Der Name darf weder
`*`
noch
`?`
enthalten.

# SIEHE AUCH

[copy](copy.md),
[edit](edit.md),
[less](less.md),
[more](more.md)

Retro-DOS - 31. Dezember 2026
