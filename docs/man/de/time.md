<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/time.md)

# NAME

**time** - die Uhrzeit zeigen oder stellen

# ÜBERSICHT

**time**
\[*uhrzeit*]

# BESCHREIBUNG

**time**
ist ein Befehl von COMMAND.COM.
Er stellt die
*uhrzeit*
in Stunden, Minuten und Sekunden, die Sekunden dürfen fehlen.
Ohne
*uhrzeit*
zeigt er die aktuelle und fragt nach einer neuen, Enter ändert nichts.

# BEISPIELE

	time 15:30

	time 15:30:05

# GRENZEN

Der Raspberry Pi vergisst Datum und Uhrzeit beim Ausschalten, wenn er keine Uhr
mit Batterie hat.
Im Netzwerk stellt
[ntpdate](ntpdate.md)
beides.

# SIEHE AUCH

[date](date.md),
[ntpdate](ntpdate.md)

Retro-DOS - 31. Dezember 2026
