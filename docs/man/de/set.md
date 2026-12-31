<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/set.md)

# NAME

**set** - Variablen zeigen oder ändern

# ÜBERSICHT

**set**
\[*name*=\[*wert*]]

# BESCHREIBUNG

**set**
ist ein Befehl von COMMAND.COM.
Er gibt der Variablen
*name*
einen
*wert*.
Fehlt der
*wert*
nach dem Gleichheitszeichen, löscht er die Variable.
**set**
allein zeigt alle Variablen.

Programme bekommen eine Kopie aller Variablen.
Batch-Dateien setzen den Wert mit
`%NAME%`
ein.
Die Namen stehen immer in Großbuchstaben, und Leerzeichen nach dem
Gleichheitszeichen gehören zum Wert.

Diese haben in Retro-DOS eine Bedeutung:

`LANG`

> Sprache der Meldungen:
> `de`
> für Deutsch, sonst Englisch.

`PATH`

> Verzeichnisse mit Programmen, siehe
> [path](path.md).

`PROMPT`

> Text vor dem Cursor, siehe
> [prompt](prompt.md).

`TEMP`

> Verzeichnis für temporäre Dateien.

`COMSPEC`

> Pfad von COMMAND.COM.

`TZ`

> Zeitzone, siehe
> [ntpdate](ntpdate.md).

`DOSVER`

> Version von MS-DOS, die
> [x86](x86.md)
> den Programmen meldet.

Soll eine Variable bei jedem Start gelten, schreibe den Befehl in
*a:&#92;autoexec.bat*.

# BEISPIELE

	set LANG=de

	set TEMP=c:\temp

# SIEHE AUCH

[command](command.md),
[path](path.md),
[prompt](prompt.md)

Retro-DOS - 31. Dezember 2026
