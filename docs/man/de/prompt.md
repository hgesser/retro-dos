<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/prompt.md)

# NAME

**prompt** - den Text vor dem Cursor ändern

# ÜBERSICHT

**prompt**
\[*text*]

# BESCHREIBUNG

**prompt**
ist ein Befehl von COMMAND.COM.
Der
*text*
erscheint immer, wenn COMMAND.COM auf einen Befehl wartet.
Ohne
*text*
sind es das Verzeichnis und
`>`.

Diese Zeichen haben eine besondere Bedeutung:

`$p`

> Laufwerk und aktuelles Verzeichnis

`$n`

> Aktuelles Laufwerk

`$d`

> Datum

`$t`

> Uhrzeit

`$v`

> Version von Retro-DOS

`$g`

> Das Zeichen
> `>`

`$l`

> Das Zeichen
> `<`

`$b`

> Das Zeichen |

`$q`

> Das Zeichen
> `=`

`$_`

> Neue Zeile

`$h`

> Das vorige Zeichen löschen

`$e`

> Escape, für Farben und andere ANSI-Sequenzen

`$$`

> Ein Dollarzeichen

Die Einstellung steht in der Variablen
`PROMPT`.

# BEISPIELE

	prompt $p$g

	prompt $t$_$p$g

	prompt $e[1;32m$p$g$e[0m

# SIEHE AUCH

[color](color.md),
[set](set.md)

Retro-DOS - 31. Dezember 2026
