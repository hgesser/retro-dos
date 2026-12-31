<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/keyb.md)

# NAME

**keyb** - die Tastaturbelegung zeigen oder ändern

# ÜBERSICHT

**keyb**
\[*belegung* \[*nummer* | *hersteller*:*produkt*]]

# BESCHREIBUNG

**keyb**
sagt Retro-DOS, welche Zeichen auf den Tasten einer USB-Tastatur stehen.
Die neue Belegung gilt sofort und bis zum Ausschalten.
Es gibt diese Belegungen:

**us**

> USA, gilt nach dem Start

**uk**

> Großbritannien, auch
> **gb**

**gr**

> Deutschland, auch
> **de**

**fr**

> Frankreich

Ohne Parameter zeigt
**keyb**
die angeschlossenen Tastaturen und ihre Belegungen.

## Mehrere Tastaturen

Jede Tastatur hat ihre eigene Belegung.

**keyb gr**

> Alle Tastaturen, auch solche, die später dazukommen.

**keyb fr 2**

> Nur Tastatur 2 aus der Liste.
> Sie behält diese Belegung bis zum Ausschalten, auch wenn du sie abziehst und
> wieder einsteckst.

**keyb fr 046d:c31c**

> Alle Tastaturen mit diesem Hersteller und Produkt, auch solche, die später
> dazukommen.
> Die Nummern stehen in der Liste und bei
> [lsusb](lsusb.md).
> Das ist der richtige Weg für
> *a:&#92;autoexec.bat*.

Eine Belegung für alle Tastaturen ersetzt die anderen, muss also zuerst kommen.
Auch der Empfänger einer Funkmaus kann in der Liste stehen, weil er auch mit
einer Tastatur funktionieren könnte.

Solange eine deutsche Tastatur die Belegung
**us**
hat, liegt das y von
**keyb**
auf der Taste Z.

# TASTEN

AltGr

> Das dritte Zeichen auf einer Taste.
> Strg und Alt zusammen wirken genauso.
> Hat die Taste keines, und bei den Belegungen
> **us**
> und
> **uk**,
> wirkt AltGr wie Alt.

Strg-Alt-F1

> Diese Tastatur auf die amerikanische Belegung umschalten.

Strg-Alt-F2

> Zurück zu ihrer eigenen Belegung.

Akzente wie ^ warten auf den nächsten Buchstaben: Aus ^ und e wird ê.
Mit der Leertaste oder einem zweiten ^ erscheint der Akzent selbst.

# RÜCKGABEWERT

0

> Die Belegung ist eingestellt, oder die Liste wurde gezeigt.

1

> Es gibt keine Tastatur mit dieser Nummer, oder es sind zu viele Regeln.

2

> Ein Parameter ist falsch.

# BEISPIELE

Deutsche Tastaturen, aber eine französische von einem bestimmten Typ, in
*a:&#92;autoexec.bat*:

	keyb gr

	keyb fr 046d:c31c

# GRENZEN

Codepage 437 hat keine Zeichen für Euro, Paragraf und die hochgestellte 3, diese Tasten
tun also nichts.
Ein Terminal an der seriellen Schnittstelle hat seine eigene Belegung,
**keyb**
ändert sie nicht.
Höchstens 16 Tastaturen und Modelle können eine eigene Belegung haben.
Zwei Tastaturen des gleichen Modells behalten ihre nur am gleichen USB-Anschluss.

# SIEHE AUCH

[command](command.md),
[lsusb](lsusb.md)

Retro-DOS - 31. Dezember 2026
