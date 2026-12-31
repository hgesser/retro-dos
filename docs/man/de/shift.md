<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/shift.md)

# NAME

**shift** - die Parameter einer Batch-Datei weiterschieben

# ÜBERSICHT

**shift**

# BESCHREIBUNG

**shift**
ist ein Befehl von COMMAND.COM für Batch-Dateien.
Danach enthält
`%1`,
was vorher in
`%2`
stand,
`%2`
enthält
`%3`
und so weiter.
So kann eine Batch-Datei mehr als neun Parameter benutzen oder alle
nacheinander bearbeiten.
Auch
`%0`
rückt weiter und enthält dann den ersten Parameter.

# BEISPIELE

	:weiter

	if "%1"=="" goto fertig

	type %1

	shift

	goto weiter

	:fertig

# SIEHE AUCH

[call](call.md),
[goto](goto.md)

Retro-DOS - 31. Dezember 2026
