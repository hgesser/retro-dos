<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/goto.md)

# NAME

**goto** - an einer anderen Stelle der Batch-Datei weitermachen

# ÜBERSICHT

**goto**
*marke*

# BESCHREIBUNG

**goto**
ist ein Befehl von COMMAND.COM für Batch-Dateien.
Die Batch-Datei macht nach der Zeile weiter, in der ein Doppelpunkt und die
*marke*
stehen.
Groß- und Kleinschreibung spielt keine Rolle.
Gibt es keine solche Zeile, endet die Batch-Datei.

# BEISPIELE

Alle Parameter zeigen:

	:weiter

	if "%1"=="" goto fertig

	echo %1

	shift

	goto weiter

	:fertig

# SIEHE AUCH

[call](call.md),
[if](if.md),
[shift](shift.md)

Retro-DOS - 31. Dezember 2026
