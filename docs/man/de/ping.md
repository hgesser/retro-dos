<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/ping.md)

# NAME

**ping** - prüfen, ob ein Gerät antwortet

# ÜBERSICHT

**ping**
\[**-n** *anzahl*]
\[**-l** *größe*]
*adresse*

# BESCHREIBUNG

**ping**
schickt kleine Pakete an ein Gerät im Netzwerk und misst, wie lange die
Antworten brauchen.
Die
*adresse*
kann auch ein Name sein.
Am Ende zeigt es die kürzeste, längste und mittlere Zeit.

Nicht jedes Gerät antwortet.
Auch ohne Antwort kann es also erreichbar sein.

# OPTIONEN

**-n** *anzahl*

> Zahl der Pakete, ohne Angabe 4.

**-l** *größe*

> Byte in jedem Paket, ohne Angabe 32.

# RÜCKGABEWERT

0

> Mindestens eine Antwort ist angekommen.

1

> Es kam keine Antwort, oder es gibt kein Netzwerk.

2

> Eine Option ist falsch.

# BEISPIELE

	ping 192.168.1.1

	ping -n 10 example.org

# SIEHE AUCH

[arp](arp.md),
[host](host.md),
[ipconfig](ipconfig.md)

Retro-DOS - 31. Dezember 2026
