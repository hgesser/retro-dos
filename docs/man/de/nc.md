<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/nc.md)

# NAME

**nc** - Dateien in zwei Fenstern verwalten

# ÜBERSICHT

**nc**
\[*verzeichnis*
\[*verzeichnis*]]

# BESCHREIBUNG

**nc**
ist ein Dateimanager im Stil des Norton Commander.
Er zeigt zwei Verzeichnisse nebeneinander.
Kopiert und verschoben wird von einer Seite zur anderen.
Unten kannst du wie gewohnt Befehle eingeben.

Mit einem oder zwei Verzeichnissen startet
**nc**
dort.
Die Sprache folgt der Variablen
`LANG`.

# TASTEN

Tab

> Zum anderen Fenster wechseln.

Enter

> Ein Verzeichnis öffnen oder ein Programm starten.

Einfg

> Eine Datei markieren.

\+, -, \*

> Dateien nach einem Muster markieren, abwählen, Markierung umkehren.

F1

> Hilfe.

F2

> Benutzermenü.

F3, F4

> Eine Datei ansehen oder bearbeiten.

F5, F6

> Kopieren oder verschieben.

F7, F8

> Verzeichnis anlegen, löschen.

F9

> Menü.

F10

> Beenden.

Alt-F1, Alt-F2

> Das Laufwerk links oder rechts wählen.

Alt-F7

> Dateien suchen.

Alt-F8

> Frühere Befehle.

Alt-F10

> Baum der Verzeichnisse.

Alt mit Buchstabe

> Zu einem Namen gehen.

Strg-O

> Die Fenster ausblenden.

Umschalt-F9

> Einstellungen, zum Beispiel für versteckte Dateien.

# DATEIEN

*a:&#92;dos&#92;ncn.ini*

> Einstellungen, werden beim Beenden gespeichert.

*a:&#92;dos&#92;ncn.mnu*

> Benutzermenü.

*a:&#92;dos&#92;ncn.ext*

> Welches Programm welche Dateien öffnet.

# BEISPIELE

	nc a:\dos c:\

# GRENZEN

Es gibt keine Maus, kein Netzwerk und keinen Blick in Archive.
Das Programm, das Daten über das Netzwerk sendet und oft auch nc heißt, ist hier
[netcat](netcat.md).

# SIEHE AUCH

[copy](copy.md),
[edit](edit.md),
[move](move.md)

Retro-DOS - 31. Dezember 2026
