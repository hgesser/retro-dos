<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/httpserv.md)

# NAME

**httpserv** - Webserver für die Dateien eines Verzeichnisses

# ÜBERSICHT

**httpserv**
\[*optionen*]

# BESCHREIBUNG

**httpserv**
zeigt ein Verzeichnis allen Browsern im Netzwerk.
Die Adresse für den Browser steht in den ersten Zeilen auf dem Bildschirm.
**httpserv**
stammt aus mTCP von Michael B. Brutman.

Jeder, der diesen Computer erreichen kann, kann alle Dateien in dem Verzeichnis
und darunter lesen.
Nichts ist verschlüsselt, auch Passwörter nicht.
Öffne
**httpserv**
deshalb nicht zum Internet.

# OPTIONEN

**-doc\_root** *verzeichnis*

> Das
> *verzeichnis*
> mit den Dateien, mit seinem Laufwerk.

**-dir\_indexes**

> Listen der Dateien zeigen.
> Sonst lassen sich nur Verzeichnisse mit
> *index.htm*
> oder
> *index.html*
> öffnen.

**-port** *nummer*

> Port, ohne Angabe 80.

**-clients** *anzahl*

> Verbindungen zur selben Zeit, höchstens 12.

**-shutdown\_at** *uhrzeit*

> Um diese
> *uhrzeit*
> beenden, zum Beispiel
> `18:30`.

**-help**

> Die Optionen zeigen.

# TASTEN

Alt-H

> Hilfe.

Alt-V

> Wie viel angezeigt wird.

Alt-L

> Die Protokolldatei ein- oder ausschalten.

Alt-X zweimal, Strg-C

> Beenden.

# DATEIEN

*a:&#92;dos&#92;etc&#92;httpserv.conf*

> Einstellungen, die du immer brauchst.
> Die Optionen haben Vorrang.

# BEISPIELE

	httpserv -doc_root d:\www -dir_indexes

# SIEHE AUCH

[ipconfig](ipconfig.md),
[wget](wget.md)

Retro-DOS - 31. Dezember 2026
