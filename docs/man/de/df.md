<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/df.md)

# NAME

**df** - Größe und freien Platz der Laufwerke zeigen

# ÜBERSICHT

**df**
\[**-h**]
\[**-k**]
\[*laufwerk oder datei ...*]

# BESCHREIBUNG

**df**
zeigt für jedes Laufwerk, was es ist, wie groß es ist und wie viel davon belegt
und frei ist.
Mit dem Namen einer Datei zeigt es das Laufwerk, auf dem sie liegt.

# OPTIONEN

**-h**

> Gut lesbare Größen mit K, M, G oder T.

**-k**

> Größen in Blöcken zu 1024 Byte.
> Das ist der Normalfall.

# RÜCKGABEWERT

0

> Alle Laufwerke wurden gezeigt.

1

> Mindestens ein Laufwerk oder eine Datei gibt es nicht.

2

> Eine Option ist falsch.

# BEISPIELE

	df -h

	df -h c: d:

# SIEHE AUCH

[dir](dir.md),
[lsusb](lsusb.md)

Retro-DOS - 31. Dezember 2026
