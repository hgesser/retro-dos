<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/busybox.md)

# NAME

**busybox** - Kommandos aus Unix: ls, grep, sed, awk und andere

# SYNTAX

*kommando*
\[*optionen*]
\[*dateien*]
**busybox**
*kommando*
\[*optionen*]
\[*dateien*]

# BESCHREIBUNG

**busybox**
ist ein einziges Programm mit vielen Kommandos aus der Unix-Welt.
Es liegt in
*a:&#92;dos&#92;unix*
und ist immer englisch.

Zu jedem Kommando gibt es eine kleine Datei mit einem Verweis darauf, zum Beispiel
*ls.com*.
Deshalb lässt sich
**ls**
wie ein eigenes Programm benutzen.
**ls --help**
erklärt die Optionen, und das geht bei fast jedem Kommando.

## Dateien und Verzeichnisse

**cat**, **chmod**, **cp**, **dd**, **du**, **find**, **ls**, **mkdir**, **mktemp**, **mv**, **rm**, **rmdir**, **split**, **stat**,
**touch**, **tree**, **truncate**

## Texte

**awk**, **comm**, **cut**, **diff**, **dos2unix**, **egrep**, **expand**, **fgrep**, **fold**, **grep**, **head**, **nl**,
**paste**, **patch**, **rev**, **sed**, **shuf**, **sort**, **tac**, **tail**, **tee**, **tr**, **unexpand**, **uniq**,
**unix2dos**, **wc**

## Bytes und Prüfsummen

**base64**, **cksum**, **cmp**, **hexdump**, **md5sum**, **od**, **sha1sum**, **sha256sum**, **strings**, **xxd**

## Für Skripte

**basename**, **bc**, **clear**, **date**, **dirname**, **echo**, **env**, **expr**, **false**, **id**, **printenv**, **printf**,
**pwd**, **readlink**, **realpath**, **seq**, **sleep**, **test**, **true**, **uname**, **which**, **whoami**, **xargs**, **yes**

## Kommandos, die es auch in DOS gibt

**find**, **sort**, **date**, **echo**
und einige andere haben in DOS einen Verwandten mit demselben Namen.
In COMMAND.COM startet dieser, in der
[bash](bash.md)
das Kommando aus Unix.
**busybox find**
meint immer das aus Unix.

## Dateinamen

In der Ausgabe trennt ein normaler Schrägstrich die Verzeichnisse.
Als Argument nehmen die meisten Kommandos auch den umgekehrten.

In COMMAND.COM werden aus Mustern wie
`*.txt`
die Namen der Dateien.
Anführungszeichen verhindern das.
Nimm dafür
`"`,
denn COMMAND.COM kennt
`'`
nicht.

## Zeilenenden

Kommandos für Texte lesen Zeilen mit &#92;r&#92;n und mit &#92;n und schreiben &#92;r&#92;n, wie in DOS
üblich.
Das gilt auch für
**sed -i**
und
**patch**.
**cat**, **head**, **tail**, **tee**, **tr**, **split**, **dd**
und
**cp**
lassen jedes Byte, wie es ist.
**unix2dos**
und
**dos2unix**
wandeln eine Datei um.

## Unterschiede zu Linux

Es gibt keine symbolischen oder harten Links und nur einen Benutzer.
**chmod**
weiß nur, ob eine Datei beschrieben werden darf.

Es läuft immer nur ein Programm, deshalb hört
**yes**
nach 1 MB auf, wenn die Ausgabe nicht auf den Bildschirm geht.

Befehle in
**awk**
startet die
[bash](bash.md).

# VERWEISE

Ein Verweis ist eine Textdatei mit der Endung
*.com*
und einer Zeile:

	#!link busybox.com

Gestartet wird dann das Programm dahinter, und es sieht den Namen des Verweises.
Ohne Verzeichnis muss es in dem des Verweises liegen.
Eigene Verweise auf beliebige Programme kannst du mit
[edit](edit.md)
schreiben.

# BEISPIELE

Die fünf größten Dateien eines Verzeichnisses:

	ls -lS | head -5

Alle Zeilen mit
`path`
in den Dateien eines Verzeichnisses und aller darunter:

	grep -rn path c:/arbeit

Ein Wort in einer Datei ersetzen:

	sed -i "s/rot/blau/g" farben.txt

Die Summe der zweiten Spalte:

	awk "{ s += $2 } END { print s }" preise.txt

# SIEHE AUCH

[bash](bash.md),
[find](find.md),
[less](less.md),
[sort](sort.md)

Retro-DOS - 2. Januar 2027
