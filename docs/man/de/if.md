<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/if.md)

# NAME

**if** - einen Befehl nur unter einer Bedingung ausführen

# ÜBERSICHT

**if**
\[**not**]
**errorlevel** *zahl* *befehl*  
**if**
\[**not**]
**exist** *datei* *befehl*  
**if**
\[**not**]
*text1*==*text2* *befehl*

# BESCHREIBUNG

**if**
ist ein Befehl von COMMAND.COM.
Er führt den
*befehl*
aus, wenn die Bedingung wahr ist, mit
**not**
dann, wenn sie falsch ist.

**errorlevel** *zahl*

> Das letzte Programm hat diese
> *zahl*
> oder eine größere zurückgegeben.
> Frage deshalb zuerst nach der größten.
> Was die Zahlen bedeuten, steht auf den Seiten der Programme.

**exist** *datei*

> Die
> *datei*
> gibt es.
> Der Name kann
> `*`
> und
> `?`
> enthalten.

*text1*==*text2*

> Beide Texte sind gleich.
> Hier zählt Groß- und Kleinschreibung.
> Setze sie in Anführungszeichen, wenn einer leer sein oder Leerzeichen enthalten
> kann.

# BEISPIELE

	if exist c:\spiele\*.bas echo Es gibt Spiele.

	if "%1"=="" goto hilfe

	find "Fehler" log.txt > ergebnis.txt

	if not errorlevel 1 echo Es gab Fehler.

# GRENZEN

`%1`
behält die Anführungszeichen eines Parameters.
Deshalb ist
`"%1"==""`
ein Syntaxfehler, wenn der Parameter mit Anführungszeichen eingegeben wurde und
Leerzeichen enthält.

# SIEHE AUCH

[command](command.md),
[goto](goto.md)

Retro-DOS - 31. Dezember 2026
