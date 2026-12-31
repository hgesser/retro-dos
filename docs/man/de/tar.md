<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/tar.md)

# NAME

**tar** - Dateien in ein Archiv packen und wieder herausholen

# ÜBERSICHT

**tar**
**c**|**x**|**t**\[**vkzjJ**]**f** *archiv*
\[**-C** *verzeichnis*]
\[*datei ...*]

# BESCHREIBUNG

**tar**
legt Dateien und ganze Verzeichnisse in ein
*archiv*
und holt sie wieder heraus.
Der erste Buchstabe sagt, was zu tun ist.
Eine
*datei*
kann
`*`
und
`?`
enthalten.

Beim Anlegen entscheidet die Endung des Archivs, wie es gepackt wird:
*.tar*
gar nicht,
*.tgz*
oder
*.tar.gz*
mit gzip,
*.tar.bz2*
mit bzip2 und
*.tar.xz*
mit xz.
Beim Lesen erkennt
**tar**
das von selbst.

Mit
`-`
als
*archiv*
schreibt
**tar**
in die Ausgabe oder liest seine Eingabe.

# OPTIONEN

**c**

> Ein
> *archiv*
> anlegen.

**x**

> Alle Dateien herausholen, oder nur die angegebenen.

**t**

> Den Inhalt auflisten.

**f** *archiv*

> Name des Archivs.

**v**

> Die Dateien bei der Arbeit nennen.

**k**

> Vorhandene Dateien behalten.
> Sonst werden sie überschrieben.

**z**

> Mit gzip packen.

**j**

> Mit bzip2 packen.

**J**

> Mit xz packen.

**-1** ... **-9**

> Von schnell bis klein.

**-C** *verzeichnis*

> Die Dateien aus diesem
> *verzeichnis*
> nehmen oder dorthin auspacken.

# RÜCKGABEWERT

0

> Alles hat geklappt.

1

> Mindestens eine Datei ließ sich nicht bearbeiten.

2

> Das Archiv lässt sich nicht lesen oder schreiben, oder eine Option ist falsch.

# BEISPIELE

	tar czf briefe.tgz briefe

	tar tf briefe.tgz

	tar xf briefe.tgz -C d:\kopie

# SIEHE AUCH

[bzip2](bzip2.md),
[gzip](gzip.md),
[unzip](unzip.md),
[xz](xz.md),
[zip](zip.md)

Retro-DOS - 31. Dezember 2026
