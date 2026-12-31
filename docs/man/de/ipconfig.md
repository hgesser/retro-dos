<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/ipconfig.md)

# NAME

**ipconfig** - die Netzwerkadapter und ihre Adressen zeigen

# ÜBERSICHT

**ipconfig**

# BESCHREIBUNG

**ipconfig**
zeigt für jeden Netzwerkadapter:

Adresse

> Die feste Adresse des Adapters.

PHY

> Der Chip, an dem das Kabel hängt.

Verbindung

> Geschwindigkeit, oder keine, wenn das Kabel fehlt.

IP-Adresse, Netzmaske, Router

> Die Einstellungen, die wir vom Router über DHCP bekommen haben.

DNS-Server

> Wer nach Namen gefragt wird, siehe
> [host](host.md).

Pakete

> Wie viele Pakete gesendet und empfangen wurden und wie viele davon fehlerhaft
> waren.

# RÜCKGABEWERT

0

> Es gibt einen Netzwerkadapter.

1

> Kein Netzwerkadapter gefunden.

2

> **ipconfig**
> hat keine Parameter.

# GRENZEN

Retro-DOS benutzt die Netzwerkbuchse.
WLAN gibt es noch nicht, und die Adressen lassen sich nicht von Hand einstellen.

# SIEHE AUCH

[arp](arp.md),
[host](host.md),
[ping](ping.md)

Retro-DOS - 31. Dezember 2026
