<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/call.md)

# NAME

**call** - eine Batch-Datei ausführen und zurückkehren

# ÜBERSICHT

**call**
*name*
\[*parameter*]

# BESCHREIBUNG

**call**
ist ein Befehl von COMMAND.COM für Batch-Dateien.
Er führt eine andere Batch-Datei aus und macht dann mit der nächsten Zeile der
aktuellen weiter.
Ohne
**call**
ersetzt die andere Batch-Datei die aktuelle, und was danach kommt, wird nie
ausgeführt.

Die
*parameter*
stehen in der anderen Batch-Datei als
`%1`
bis
`%9`
bereit.
**call**
geht auch mit Programmen und Befehlen, dort ändert es aber nichts.

# BEISPIELE

	call sichern.bat d:\briefe

# GRENZEN

Höchstens acht Batch-Dateien können sich gegenseitig aufrufen.

# SIEHE AUCH

[command](command.md),
[goto](goto.md),
[shift](shift.md)

Retro-DOS - 31. Dezember 2026
