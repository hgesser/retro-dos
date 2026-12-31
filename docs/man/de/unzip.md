<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/unzip.md)

# NAME

**unzip** - Dateien aus einem ZIP-Archiv holen

# ÜBERSICHT

**unzip**
\[**-ltponjq**]
*archiv*
\[*datei ...*]
\[**-d** *verzeichnis*]

# BESCHREIBUNG

**unzip**
holt alle Dateien aus dem
*archiv*,
oder nur die angegebenen, mit ihren Verzeichnissen.
Die Namen können
`*`
und
`?`
enthalten.
Die Endung
*.zip*
darf fehlen.

Gibt es eine Datei schon, fragt
**unzip**
nach.

# OPTIONEN

**-l**

> Nur den Inhalt auflisten.

**-t**

> Nur prüfen, ob das Archiv in Ordnung ist.

**-p**

> Die Dateien in die Ausgabe schreiben, zum Beispiel in eine Pipe.

**-d** *verzeichnis*

> In dieses
> *verzeichnis*
> auspacken.

**-o**

> Vorhandene Dateien immer überschreiben.

**-n**

> Vorhandene Dateien nie überschreiben.

**-j**

> Ohne Verzeichnisse auspacken.

**-q**

> Nur Fehler anzeigen.

# RÜCKGABEWERT

0

> Alles hat geklappt.

1

> Mindestens eine Datei ließ sich nicht auspacken oder wurde nicht gefunden.

2

> Das Archiv lässt sich nicht lesen, oder eine Option ist falsch.

# BEISPIELE

	unzip -l spiele.zip

	unzip spiele.zip -d c:\spiele

	unzip -p spiele.zip liesmich.txt | more

# GRENZEN

**unzip**
überspringt verschlüsselte Dateien.

# SIEHE AUCH

[tar](tar.md),
[zip](zip.md)

Retro-DOS - 31. Dezember 2026
