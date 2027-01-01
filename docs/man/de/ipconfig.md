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
> Bei einem WLAN ohne Verbindung der Grund.

Name

> Nur bei einem WLAN: sein Name und die Stärke des Signals in dBm, siehe
> [iwlist](iwlist.md).

IP-Adresse, Netzmaske, Router

> Die Einstellungen, die wir vom Router über DHCP bekommen haben.

DNS-Server

> Wer nach Namen gefragt wird, siehe
> [host](host.md).

Pakete

> Wie viele Pakete gesendet und empfangen wurden und wie viele davon fehlerhaft
> waren.

Der erste Adapter in der Liste ist der benutzte.
Ein Kabel hat Vorrang vor einem WLAN.
Wird es eingesteckt oder gezogen, wechselt Retro-DOS zum anderen und bekommt eine
neue Adresse.
Verbindungen, die in diesem Moment offen sind, enden.

Wie man sich mit einem WLAN verbindet, steht in
[iwlist](iwlist.md).

# RÜCKGABEWERT

0

> Es gibt einen Netzwerkadapter.

1

> Kein Netzwerkadapter gefunden.

2

> **ipconfig**
> hat keine Parameter.

# GRENZEN

Die Adressen lassen sich nicht von Hand einstellen.

# SIEHE AUCH

[arp](arp.md),
[host](host.md),
[iwlist](iwlist.md),
[ping](ping.md)

Retro-DOS - 31. Dezember 2026
