<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/file.md)

# NAME

**file** - am Inhalt erkennen, was eine Datei enthält

# ÜBERSICHT

**file**
\[**-b**]
\[**-i**]
\[**-k**]
*datei ...*

# BESCHREIBUNG

**file**
sieht sich den Anfang jeder
*datei*
an und sagt, was sie ist, zum Beispiel ein Text, ein Bild oder ein Archiv.
Die Endung des Namens spielt keine Rolle.
Die Namen können
`*`
und
`?`
enthalten.

**file**
kennt sehr viele Formate.
Es ist das gleichnamige Programm aus Unix, und seine Meldungen sind immer
englisch.

# OPTIONEN

**-b**

> Die Namen der Dateien nicht zeigen.

**-i**

> Den Typ wie im Internet zeigen, zum Beispiel
> `text/plain`.

**-k**

> Nicht beim ersten Treffer aufhören.

**--help**

> Alle Optionen zeigen.

# DATEIEN

*a:&#92;dos&#92;magic.mgc*

> Die Regeln, nach denen die Formate erkannt werden.
> Die Variable
> `MAGIC`
> kann eine andere Datei nennen.

# BEISPIELE

	file foto.jpg

	file c:\downloads\*

# SIEHE AUCH

[dir](dir.md),
[type](type.md)

Retro-DOS - 31. Dezember 2026
