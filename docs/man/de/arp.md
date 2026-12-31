<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/arp.md)

# NAME

**arp** - zeigen, welcher Netzwerkadapter eine IP-Adresse hat

# ÜBERSICHT

**arp**
\[*adresse*]

# BESCHREIBUNG

Geräte im selben Netzwerk finden sich über die Adresse ihres Netzwerkadapters.
**arp**
zeigt die Adressen, die Retro-DOS bisher kennt.
Mit einer
*adresse*
fragt es im Netzwerk nach dem Adapter, der sie hat.
Die
*adresse*
kann auch ein Name sein.

# RÜCKGABEWERT

0

> Der Adapter ist bekannt, oder die Liste wurde gezeigt.

1

> Es kam keine Antwort, oder es gibt kein Netzwerk.

2

> Zu viele Parameter.

# BEISPIELE

	arp

	arp 192.168.1.1

# GRENZEN

**arp**
findet nur Geräte im selben Netzwerk, nicht hinter einem Router.

# SIEHE AUCH

[host](host.md),
[ipconfig](ipconfig.md),
[ping](ping.md)

Retro-DOS - 31. Dezember 2026
