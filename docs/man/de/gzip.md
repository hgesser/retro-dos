<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/gzip.md)

# NAME

**gzip** - eine Datei im Format gzip packen oder auspacken

# ÜBERSICHT

**gzip**
\[**-cdfktv**]
\[**-1** ... **-9**]
\[*datei ...*]

# BESCHREIBUNG

**gzip**
packt jede
*datei*
und ersetzt sie durch eine kleinere mit der Endung
*.gz*.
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

**gzip**
ist schnell, und fast jedes System kann seine Dateien lesen.
Mit
[bzip2](bzip2.md)
und
[xz](xz.md)
werden sie meistens kleiner.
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

	gzip -v brief.txt

	gzip -d brief.txt.gz

	dir a:\dos | gzip > liste.gz

# SIEHE AUCH

[bzip2](bzip2.md),
[tar](tar.md),
[xz](xz.md),
[zip](zip.md)

Retro-DOS - 31. Dezember 2026
