<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/zip.md)

# NAME

**zip** - Dateien in ein ZIP-Archiv packen

# ÜBERSICHT

**zip**
\[**-rjq**]
\[**-0** ... **-9**]
*archiv* *datei ...*  
**zip**
**-d**
\[**-q**]
*archiv* *datei ...*

# BESCHREIBUNG

**zip**
packt Dateien in das
*archiv*.
Gibt es das schon, ergänzt
**zip**
die Dateien und ersetzt solche mit demselben Namen.
Die Namen können
`*`
und
`?`
enthalten.
Die Endung
*.zip*
darf fehlen.

# OPTIONEN

**-r**

> Auch Verzeichnisse mit allem darin packen.

**-j**

> Die Namen ohne Verzeichnisse speichern.

**-d**

> Dateien aus dem
> *archiv*
> löschen.

**-q**

> Nur Fehler anzeigen.

**-0**

> Nicht packen, nur speichern.

**-1** ... **-9**

> Von schnell bis klein, ohne Angabe 6.

# RÜCKGABEWERT

0

> Alles hat geklappt.

1

> Mindestens eine Datei ließ sich nicht bearbeiten.

2

> Das Archiv lässt sich nicht lesen oder schreiben, oder eine Option ist falsch.

# BEISPIELE

	zip briefe *.txt

	zip -r spiele.zip spiele

	zip -d spiele.zip spiele\alt.bas

# SIEHE AUCH

[tar](tar.md),
[unzip](unzip.md)

Retro-DOS - 31. Dezember 2026
