<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/bzip2.md)

# NAME

**bzip2** - eine Datei im Format bzip2 packen oder auspacken

# ÜBERSICHT

**bzip2**
\[**-cdfktv**]
\[**-1** ... **-9**]
\[*datei ...*]

# BESCHREIBUNG

**bzip2**
packt jede
*datei*
und ersetzt sie durch eine kleinere mit der Endung
*.bz2*.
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

**bzip2**
packt meistens besser als
[gzip](gzip.md),
ist aber langsamer.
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

> Von schnell bis klein, ohne Angabe 9.

# RÜCKGABEWERT

0

> Alles hat geklappt.

1

> Mindestens eine Datei ließ sich nicht bearbeiten.

2

> Eine Option ist falsch.

# BEISPIELE

	bzip2 -v brief.txt

	bzip2 -d brief.txt.bz2

	bzip2 -dc liste.txt.bz2 | more

# SIEHE AUCH

[gzip](gzip.md),
[tar](tar.md),
[xz](xz.md),
[zip](zip.md)

Retro-DOS - 31. Dezember 2026
