<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/cd.md)

# NAME

**cd**,
**chdir** - das aktuelle Verzeichnis zeigen oder wechseln

# ÜBERSICHT

**cd**
\[*pfad*]  
**cd**
*laufwerk*:

# BESCHREIBUNG

**cd**
ist ein Befehl von COMMAND.COM.
Er wechselt in das Verzeichnis
*pfad*.
Ohne
*pfad*
zeigt er das aktuelle Verzeichnis.

Jedes Laufwerk hat sein eigenes aktuelles Verzeichnis.
Steht im
*pfad*
ein anderes Laufwerk, wechselt
**cd**
das Verzeichnis dort, aber nicht das aktuelle Laufwerk.
Um das Laufwerk zu wechseln, tippst du seinen Buchstaben mit einem Doppelpunkt,
zum Beispiel
`c:`.

`..`
ist das Verzeichnis darüber.
Das Leerzeichen vor
`..`
und
`\`
darf fehlen.

# BEISPIELE

	cd \dos

	cd ..

	cd "c:\meine dateien"

In ein Verzeichnis auf einem anderen Laufwerk wechseln:

	c:

	cd \spiele

# SIEHE AUCH

[dir](dir.md),
[md](md.md),
[rd](rd.md)

Retro-DOS - 31. Dezember 2026
