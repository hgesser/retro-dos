<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/netsurf.md)

# NAME

**netsurf** - grafischer Webbrowser

# ÜBERSICHT

**netsurf**
\[**-w** *breite* **-h** *höhe*]
\[*adresse* | *datei*]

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

> Das Laden abbrechen.

Alt-Links, Alt-Rechts

> Zurück und vor.

Bild auf, Bild ab

> Blättern, wie mit dem Rad der Maus.

Strg-Q

> Beenden.

# DATEIEN

*a:&#92;dos&#92;netsurf*

> Dateien des Browsers, etwa die Startseite.

*a:&#92;dos&#92;etc&#92;ssl&#92;cert.pem*

> Zertifikate der Stellen, denen
> **netsurf**
> vertraut.

*a:&#92;dos&#92;etc&#92;netsurf&#92;Choices*

> Einstellungen, wenn du welche brauchst.

# BEISPIELE

	netsurf example.com

	netsurf http://192.168.1.10:8080/

	netsurf seite.htm

	netsurf foto.jpg

	netsurf a:\

# GRENZEN

JavaScript gibt es nicht, manche Seiten bleiben deshalb leer oder unvollständig.
Cookies und Anmeldungen sind nach dem Beenden vergessen.
Um eine Datei herunterzuladen, nimm
[wget](wget.md).

HTTPS braucht die Zufallszahlen des Raspberry Pi und geht deshalb nicht in QEMU.
Für die Prüfung der Zertifikate muss das Datum stimmen, siehe
[ntpdate](ntpdate.md).

# SIEHE AUCH

[ntpdate](ntpdate.md),
[paint](paint.md),
[wget](wget.md)

Retro-DOS - 31. Dezember 2026
