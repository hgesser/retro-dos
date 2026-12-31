<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/less.md)

# NAME

**less** - eine Textdatei zeigen, mit Suche

# ÜBERSICHT

**less**
\[*datei*]

# BESCHREIBUNG

**less**
zeigt die Textdatei
*datei*
auf dem ganzen Bildschirm.
Anders als
[more](more.md)
kann es auch zurückblättern und suchen.
Ohne
*datei*
liest es seine Eingabe, arbeitet also auch hinter einer Pipe.
Die Tasten sind dieselben wie in
[man](man.md).

Geht die Ausgabe in eine Datei oder in eine Pipe, gibt
**less**
den Text nur weiter.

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

# RÜCKGABEWERT

0

> Der Text wurde gezeigt.

1

> Die
> *datei*
> lässt sich nicht lesen, oder sie ist zu lang für den Speicher.

2

> Die Zahl der Parameter ist falsch, oder es gibt keine Eingabe.

# BEISPIELE

	less a:\autoexec.bat

	dir a:\dos | less

# GRENZEN

Zeilen mit mehr als 80 Zeichen gehen in der nächsten Bildschirmzeile weiter.
**less**
liest zuerst den ganzen Text, ein sehr langer braucht deshalb einen Moment.
Umlaute und andere Sonderzeichen stimmen nur im Zeichensatz 437 von DOS, nicht
in UTF-8.

# SIEHE AUCH

[edit](edit.md),
[find](find.md),
[man](man.md),
[more](more.md),
[type](type.md)

Retro-DOS - 31. Dezember 2026
