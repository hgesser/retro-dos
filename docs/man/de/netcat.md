<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/netcat.md)

# NAME

**netcat** - Daten über das Netzwerk senden und empfangen

# ÜBERSICHT

**netcat**
**-target** *adresse* *port*
\[*optionen*]  
**netcat**
**-listen** *port*
\[*optionen*]

# BESCHREIBUNG

**netcat**
verbindet sich mit einem Programm auf einem anderen Computer oder wartet auf
eine Verbindung.
Was du tippst, wird gesendet, und was ankommt, wird gezeigt.
Mit Umleitungen überträgt
**netcat**
Dateien.
Auf anderen Systemen heißt das Programm meistens nc, hier ist das der
Dateimanager
[nc](nc.md).
**netcat**
stammt aus mTCP von Michael B. Brutman.

# OPTIONEN

**-target** *adresse* *port*

> Mit dieser
> *adresse*
> verbinden, auch ein Name geht.

**-listen** *port*

> Auf eine Verbindung warten.

**-bin**

> Die Daten nicht verändern.
> Nötig für alle Dateien, die kein Text sind.

**-telnet\_nl**

> Zeilen wie bei Telnet mit zwei Zeichen beenden.

**-char**

> Jede Taste sofort senden statt ganzer Zeilen.

**-noecho**

> Nicht zeigen, was du tippst.

**-w** *sekunden*

> Nach dem Ende der Eingabe so lange auf weitere Daten warten.

**-nocorc**

> Unsere Seite offen lassen, wenn die andere schließt.

**-srcport** *port*

> Auf unserer Seite diesen
> *port*
> benutzen.

**-verbose**

> Mehr Meldungen zeigen.

**-help**

> Die Optionen zeigen.

# TASTEN

Strg-Z, Alt-X

> Die Eingabe beenden.
> Mit
> **-bin**
> nur Alt-X.

Alt-E

> Zeigen, was du tippst, oder nicht.

Alt-S

> Zeigen, wie viel gesendet und empfangen wurde.

Alt-H

> Hilfe.

Strg-C

> Beenden.

# BEISPIELE

Eine Datei empfangen und dann von einem anderen Computer mit Retro-DOS senden:

	netcat -listen 5555 -bin > datei.zip

	netcat -target 192.168.1.20 5555 -bin < datei.zip

# GRENZEN

Nichts ist verschlüsselt.

# SIEHE AUCH

[host](host.md),
[ipconfig](ipconfig.md),
[sniffer](sniffer.md),
[wget](wget.md)

Retro-DOS - 31. Dezember 2026
