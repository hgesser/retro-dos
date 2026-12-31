<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/netsurf.md)

# NAME

**netsurf** - grafischer Webbrowser

# ÜBERSICHT

**netsurf**
\[**-w** *breite* **-h** *höhe*]
\[*adresse* | *datei*]
**netsurf**
`?`
*wörter*

# BESCHREIBUNG

**netsurf**
zeigt Webseiten mit CSS, Tabellen und Bildern auf dem großen Bildschirm.
Es lädt sie mit HTTP und HTTPS und kennt Links, Formulare, Anmeldungen und Cookies.
Ohne Argument zeigt es eine Startseite.

Eine
*adresse*
ohne
`http://`
oder
`https://`
bekommt
`https://`,
IP-Adressen, Namen ohne Punkt und solche mit Port aber
`http://`.
Ist das Zertifikat eines Servers ungültig, zeigt
**netsurf**
eine Warnung und fragt, ob es weitergehen soll.

Die
*datei*
kann auch ein Verzeichnis oder ein einzelnes Bild sein.
Es kennt PNG, JPEG, GIF, WebP, BMP, ICO und einfache Zeichnungen in SVG.

Mit einem Fragezeichen sucht
**netsurf**
im Web nach den
*wörtern*.
In der Adresszeile ist es nur für Wörter nötig, die wie eine Adresse aussehen.
Ein einzelnes Wort führt zu einem Server, wenn es in der Datei
*hosts*
steht oder ein Schrägstrich folgt:
`nas/`.

# OPTIONEN

**-w** *breite* **-h** *höhe*

> Größe des Bildschirms in Punkten.
> Sonst benutzt
> **netsurf**
> den größtmöglichen.

# TASTEN

Strg-L

> Zur Adresszeile gehen.
> Auch dort gehen Pfade wie
> *a:&#92;seite.htm*.

F5

> Die Seite neu laden.

Esc

> Das Laden oder die Downloads abbrechen.

Alt-Links, Alt-Rechts

> Zurück und vor.

Bild auf, Bild ab

> Blättern, wie mit dem Rad der Maus.

F3, F4

> Die Seite kleiner oder größer machen.

F2

> Zurück zur normalen Größe.

Strg-D

> Ein Lesezeichen für die Seite setzen oder entfernen.

Strg-B

> Die Lesezeichen zeigen.

Strg-S

> Die Seite oder das Bild speichern.

Strg-Q

> Beenden.

# DOWNLOADS

**netsurf**
speichert Dateien, die es nicht anzeigen kann, etwa Archive.
Eine vorhandene Datei wird nie überschrieben, die neue bekommt dann eine Nummer.
Die Zeile ganz unten zeigt den Fortschritt.

# UMGEBUNG

`DOWNLOADS`

> Verzeichnis für Downloads.
> Sonst kommen sie ins aktuelle.

`BOOKMARKS`

> Datei mit den Lesezeichen.
> Laufwerk A: vergisst Änderungen beim Ausschalten, besser ist also eine Datei auf einem anderen.

# DATEIEN

*a:&#92;dos&#92;netsurf*

> Dateien des Browsers, etwa die Startseite.

*a:&#92;dos&#92;etc&#92;ssl&#92;cert.pem*

> Zertifikate der Stellen, denen
> **netsurf**
> vertraut.

*a:&#92;dos&#92;etc&#92;netsurf.conf*

> Die Suchmaschine: das Wort
> `search`
> und eine Adresse, in der
> `%s`
> für die Suchwörter steht.
> Zuerst ist es DuckDuckGo.

*a:&#92;dos&#92;etc&#92;netsurf&#92;bookmarks.htm*

> Die Lesezeichen, eine Seite mit einem Link in jeder Zeile.

*a:&#92;dos&#92;netsurf&#92;fonts*

> Die Schriften.

*a:&#92;dos&#92;etc&#92;netsurf&#92;Choices*

> Einstellungen, wenn du welche brauchst.

# BEISPIELE

	netsurf example.com

	netsurf? ms-dos befehle

	netsurf http://192.168.1.10:8080/

	netsurf seite.htm

	netsurf foto.jpg

	netsurf a:\

	set BOOKMARKS=d:\bookmarks.htm

# GRENZEN

JavaScript gibt es nicht, manche Seiten bleiben deshalb leer oder unvollständig.
Cookies und Anmeldungen sind nach dem Beenden vergessen.
Eigene Schriften der Seiten kennt es nicht.

HTTPS braucht die Zufallszahlen des Raspberry Pi und geht deshalb nicht in QEMU.
Für die Prüfung der Zertifikate muss das Datum stimmen, siehe
[ntpdate](ntpdate.md).

# SIEHE AUCH

[ntpdate](ntpdate.md),
[paint](paint.md),
[wget](wget.md)

Retro-DOS - 31. Dezember 2026
