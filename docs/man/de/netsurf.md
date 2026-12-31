<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/netsurf.md)

# NAME

**netsurf** - grafischer Webbrowser

# ÜBERSICHT

**netsurf**
\[**-w** *breite* **-h** *höhe*]
\[*datei*]

# BESCHREIBUNG

**netsurf**
zeigt Webseiten mit CSS, Tabellen und Bildern auf dem großen Bildschirm.
Bisher kann es nur lokale Dateien öffnen.
Ohne
*datei*
zeigt es eine Startseite.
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

*a:&#92;dos&#92;etc&#92;netsurf&#92;Choices*

> Einstellungen, wenn du welche brauchst.

# BEISPIELE

	netsurf seite.htm

	netsurf foto.jpg

	netsurf a:\

# GRENZEN

Seiten aus dem Netzwerk und JavaScript gibt es noch nicht.
Um eine Seite herunterzuladen, nimm
[wget](wget.md).

# SIEHE AUCH

[paint](paint.md),
[wget](wget.md)

Retro-DOS - 31. Dezember 2026
