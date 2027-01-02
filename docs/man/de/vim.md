<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/vim.md)

# NAME

**vim**,
**vi** - Textdateien bearbeiten

# ÜBERSICHT

**vim**
\[**-R**]
\[**-o** | **-O**]
\[**+**\[*zeile*]]
\[*datei ...*]
**vim**
**-**

# BESCHREIBUNG

**vim**
ist der Editor Vim, eine verbesserte Fassung des
**vi**
von Unix.
**vi**
startet dasselbe Programm.

**vim**
kennt mehrere Modi.
Am Anfang ist jede Taste ein Befehl.
Nach
**i**
schreiben die Tasten Text, bis Esc das beendet.
Ein
**:**
führt zu einer Befehlszeile unten am Bildschirm.

Mit
**-**
statt einer Datei kommt der Text aus der Eingabe, zum Beispiel aus einer Pipe.
**vim**
ist immer englisch.

# OPTIONEN

**-R**

> Die Dateien nur zum Lesen öffnen.

**-o**, **-O**

> Jede Datei in einem eigenen Fenster zeigen, untereinander oder nebeneinander.

**+**&zwnj;*zeile*

> In dieser Zeile anfangen, mit
> **+**
> allein in der letzten.

**--version**

> Die Version zeigen und was sie enthält.

# TASTEN

Esc

> Zurück zu den Befehlen.

i, a, o

> Vor dem Cursor schreiben, dahinter oder in einer neuen Zeile.

h, j, k, l

> Links, runter, hoch, rechts.
> Die Pfeiltasten gehen auch.

w, b, 0, $

> Nächstes Wort, voriges Wort, Anfang und Ende der Zeile.

gg, G, 12G

> Erste Zeile, letzte Zeile, Zeile 12.

x, dd, dw

> Ein Zeichen, eine Zeile, ein Wort löschen.

yy, p

> Eine Zeile kopieren, Kopiertes oder Gelöschtes einfügen.

v, V, Strg-V

> Zeichen, Zeilen oder einen Block für den nächsten Befehl markieren.

u, Strg-R

> Rückgängig machen, wiederherstellen.

.

> Die letzte Änderung wiederholen.

/text, n

> Suchen, weitersuchen.

Strg-W w

> Nächstes Fenster.

# BEFEHLE

**:w**, **:w** *datei*

> Speichern.

**:q**, **:q!**

> Beenden, oder beenden ohne zu speichern.

**:wq**, **:wqa**

> Speichern und beenden, für alle Dateien.

**:e** *datei*

> Eine andere Datei öffnen.
> Tab ergänzt Namen.

**:%s/alt/neu/g**

> Überall ersetzen.

**:split**, **:vsplit**

> Das Fenster teilen.

**:!**&zwnj;*befehl*

> Einen Befehl von COMMAND.COM ausführen.

**:r !**&zwnj;*befehl*

> Seine Ausgabe einfügen.

**:help**, **:help** *thema*

> Die ausführliche Hilfe von Vim auf Englisch, zum Beispiel
> **:help dd**.
> Tab ergänzt Themen.
> Strg-] springt zum Thema unter dem Cursor, Strg-O zurück, und
> **:q**
> schließt das Fenster.

**:helpgrep** *text*

> Die ganze Hilfe durchsuchen, mit
> **:cn**
> zum nächsten Treffer.

**:set number**, **:set ff=unix**

> Zeilennummern zeigen, oder mit Zeilenenden wie unter Unix speichern.

# FARBEN

**vim**
färbt Programme in C, C++ und BASIC, Batch-Dateien, Makefiles und einfache Dateien mit Einstellungen, und rückt in
ihnen neue Zeilen passend ein.
Die Art der Datei erkennt es am Namen.

**:syntax off**, **:syntax on**

> Farben aus- und einschalten.

**:set ft=basic**

> Die Art selbst angeben: c, cpp, basic, freebasic, dosbatch, make oder conf.

**:filetype indent off**

> Nicht mehr nach der Sprache einrücken.

# ZEICHENSÄTZE

**vim**
erkennt, ob ein Text in UTF-8 geschrieben ist, wie auf dem Mac und unter Linux, oder im Zeichensatz 437 von DOS, und
speichert ihn wieder genauso.
Neue Texte und solche ohne Umlaute und andere Sonderzeichen bekommen den Zeichensatz 437.

**:set fenc?**

> Zeigen, welcher es ist: utf-8 oder cp437.

**:set fenc=utf-8**, **:set fenc=cp437**

> Beim nächsten Speichern umwandeln.
> Meldet
> **vim**
> dabei E513, enthält der Text ein Zeichen, das es in 437 nicht gibt.
> Die Datei bleibt dann, wie sie war.

**:e ++enc=cp1252**

> Den Text neu lesen, hier mit dem Zeichensatz von Windows.

**set fileencoding=utf-8**

> In
> *\_vimrc*:
> neue Texte in UTF-8 speichern.

# DATEIEN

*a:&#92;dos&#92;vim*

> Einstellungen für alle.

*\_vimrc*

> Deine eigenen Einstellungen, in jeder Zeile ein Befehl wie
> **:set**
> ohne den Doppelpunkt.
> **vim**
> sucht im Hauptverzeichnis der Laufwerke ab C: oder im Verzeichnis aus der Variable
> `HOME`.

*\_viminfo*

> Hier merkt sich
> **vim**
> im selben Verzeichnis die letzten Befehle, das zuletzt Kopierte und die Stelle in jeder Datei.
> Mit
> **set viminfo=**
> in
> *\_vimrc*
> lässt es das.

*.name.swp*

> Liegt neben einer Datei, solange sie geöffnet ist.
> Wurde der Rechner inzwischen ausgeschaltet, holt
> **vim** **-r** *datei*
> den Text zurück.

# BEISPIELE

	vim c:\autoexec.bat

	vim -O alt.txt neu.txt

	dir | vim -

# EINSCHRÄNKUNGEN

Farben für andere Sprachen fehlen.
Die Hilfe von Vim beschreibt auch einiges, was es hier nicht gibt, siehe
**:help retrodos**.
Der Bildschirm zeigt nur Zeichen von DOS.
Für andere, zum Beispiel das Eurozeichen, steht dort ein ähnliches oder ein Fragezeichen, im Text bleiben sie erhalten.
Eine Maus gibt es nicht.

# SIEHE AUCH

[edit](edit.md),
[less](less.md)

Retro-DOS - 2. Januar 2027
