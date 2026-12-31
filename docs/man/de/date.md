<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/date.md)

# NAME

**date** - das Datum zeigen oder stellen

# ÜBERSICHT

**date**
\[*datum*]

# BESCHREIBUNG

**date**
ist ein Befehl von COMMAND.COM.
Er stellt das Datum.
Ohne
*datum*
zeigt er das aktuelle und fragt nach einem neuen, Enter ändert nichts.

Du kannst immer
`2026-12-31`
oder
`31.12.2026`
schreiben.
Bei anderen Trennzeichen hängt die Reihenfolge von der Sprache ab, siehe
`LANG`
in
[set](set.md).

# BEISPIELE

	date 31.12.2026

# GRENZEN

Der Raspberry Pi vergisst Datum und Uhrzeit beim Ausschalten, wenn er keine Uhr
mit Batterie hat.
Im Netzwerk stellt
[ntpdate](ntpdate.md)
beides.

# SIEHE AUCH

[ntpdate](ntpdate.md),
[time](time.md)

Retro-DOS - 31. Dezember 2026
