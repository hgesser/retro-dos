<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/ircjr.md)

# NAME

**ircjr** - über IRC chatten

# ÜBERSICHT

**ircjr**
\[**-nick** *name*]
\[**-port** *nummer*]
*server*
\[#*kanal*]

# BESCHREIBUNG

**ircjr**
verbindet sich mit einem
*server*
für IRC, auf dem viele Leute in Kanälen chatten.
Zeilen ohne
`/`
am Anfang gehen an den Kanal des aktuellen Fensters.
**ircjr**
stammt aus mTCP von Michael B. Brutman.

Diese Befehle braucht man am häufigsten, andere gehen unverändert an den Server:

`/join #name`

> Einen Kanal betreten.

`/part #name`

> Einen Kanal verlassen.

`/query name`

> Ein Fenster für ein privates Gespräch öffnen.

`/msg name text`

> Eine private Nachricht senden.

`/me text`

> Sagen, was du gerade tust.

`/nick name`

> Deinen Namen ändern.

`/quit`

> Beenden.

# OPTIONEN

**-nick** *name*

> Dein Name im Chat.

**-port** *nummer*

> Port des Servers, ohne Angabe 6667.

**-help**

> Die Optionen zeigen.

# TASTEN

Alt-1 bis Alt-9

> Zu einem Fenster gehen.

Alt-0

> Zum Fenster des Servers gehen.

Bild auf, Bild ab

> Ältere und neuere Zeilen.

Alt-C

> Das Fenster schließen.

Alt-L

> Das Fenster in eine Datei schreiben.

Alt-T

> Die Uhrzeit jeder Zeile zeigen.

Alt-H

> Hilfe.

Alt-X, Strg-C

> Beenden.

# DATEIEN

*a:&#92;dos&#92;etc&#92;ircjr.conf*

> Einstellungen, die du immer brauchst, etwa dein Name.

# BEISPIELE

	ircjr -nick Anna irc.libera.chat #retro

# GRENZEN

Nichts ist verschlüsselt, andere im Netzwerk können also Nachrichten und
Passwörter lesen.
Server, die nur TLS erlauben, gehen nicht.

# SIEHE AUCH

[netcat](netcat.md)

Retro-DOS - 31. Dezember 2026
