<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/man.md)

# NAME

**man** - die Hilfeseite zu einem Programm zeigen

# ÜBERSICHT

**man**
\[*name*]

# BESCHREIBUNG

**man**
zeigt die Seite über das Programm oder den Befehl
*name*.
Ohne
*name*
listet es alle Seiten auf.

Die Variable
`LANG`
bestimmt die Sprache, zum Beispiel
`set LANG=de`
für Deutsch.
Gibt es eine Seite in dieser Sprache nicht, erscheint die englische.

Geht die Ausgabe in eine Datei oder in eine Pipe, schreibt
**man**
reinen Text ohne Farben.

# TASTEN

Auf, Ab

> Eine Zeile zurück oder vor.
> Enter wirkt wie Ab.

Leertaste, Bild ab

> Nächste Seite.

b, Bild auf

> Vorige Seite.

Pos1, Ende

> Anfang oder Ende des Textes.

/

> Einen Text suchen, Groß- und Kleinschreibung spielt keine Rolle.

n, N

> Nächste oder vorige Stelle mit diesem Text.

q, Esc

> Beenden.

# DATEIEN

*a:&#92;dos&#92;man&#92;en*, *a:&#92;dos&#92;man&#92;de*

> Die fertigen Seiten auf Englisch und Deutsch.

# BEISPIELE

	man dir

	man wget > wget.txt

# SIEHE AUCH

[less](less.md),
[more](more.md)

Retro-DOS - 31. Dezember 2026
