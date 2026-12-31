<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/xz.md)

# NAME

**xz** - eine Datei im Format xz packen oder auspacken

# ÜBERSICHT

**xz**
\[**-cdfktv**]
\[**-1** ... **-9**]
\[*datei ...*]

# BESCHREIBUNG

**xz**
packt jede
*datei*
und ersetzt sie durch eine kleinere mit der Endung
*.xz*.
Mit
**-d**
packt es solche Dateien wieder aus.
Die Namen können
`*`
und
`?`
enthalten.

Ohne
*datei*
packt es seine Eingabe und schreibt das Ergebnis in die Ausgabe, arbeitet also
auch in einer Pipe.

**xz**
macht meistens die kleinsten Dateien, braucht aber mehr Zeit und Speicher als
[gzip](gzip.md)
und
[bzip2](bzip2.md).
Ganze Verzeichnisse packt
[tar](tar.md).

# OPTIONEN

**-c**

> In die Ausgabe schreiben, keine Dateien ändern.

**-d**

> Auspacken.

**-f**

> Vorhandene Dateien ohne Nachfrage überschreiben.

**-k**

> Die Originaldatei behalten.

**-t**

> Nur prüfen, ob die gepackte Datei in Ordnung ist.

**-v**

> Zeigen, wie viel Platz gespart wurde.

**-1** ... **-9**

> Von schnell bis klein, ohne Angabe 6.

# RÜCKGABEWERT

0

> Alles hat geklappt.

1

> Mindestens eine Datei ließ sich nicht bearbeiten.

2

> Eine Option ist falsch.

# BEISPIELE

	xz -v brief.txt

	xz -d brief.txt.xz

	xz -dc liste.txt.xz | more

# SIEHE AUCH

[bzip2](bzip2.md),
[gzip](gzip.md),
[tar](tar.md),
[zip](zip.md)

Retro-DOS - 31. Dezember 2026
