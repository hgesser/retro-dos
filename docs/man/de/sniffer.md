<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/sniffer.md)

# NAME

**sniffer** - die Pakete im Netzwerk zeigen

# ÜBERSICHT

**sniffer**
\[*optionen*]
\[*filter*]
\[**-run** *befehl*]

# BESCHREIBUNG

**sniffer**
zeigt, was über den Netzwerkadapter geht: Zeit, Protokoll, Absender, Empfänger
und Zahl der Byte.
Mit q, Esc oder Strg-C beendest du es.

Es kann nur ein Programm zur selben Zeit laufen.
Um die Pakete eines anderen zu sehen, lass es von
**sniffer**
mit
**-run**
starten.
Sie werden gezeigt, wenn es fertig ist.

Die Dateien, die
**sniffer**
schreibt, haben das Format pcap.
Wireshark und tcpdump können sie lesen.

# OPTIONEN

**-x**

> Auch den Inhalt der Pakete zeigen.

**-w** *datei*

> Die Pakete in eine
> *datei*
> schreiben.

**-r** *datei*

> Die Pakete einer solchen
> *datei*
> zeigen.

**-n** *anzahl*

> Nach so vielen Paketen aufhören.

**-s** *größe*

> Von jedem Paket nur so viele Byte behalten.

**-q**

> Pakete nicht zeigen, nur schreiben.

**-run** *befehl*

> Aufzeichnen, während dieser
> *befehl*
> läuft.
> Das muss die letzte Option sein, nach dem Filter.

Der Filter wählt Pakete aus.
Bei mehreren Bedingungen müssen alle wahr sein.
`not`
kehrt die nächste um.

`arp`, '`ip, '`ip6, '`icmp, '`tcp, '`udp, '`dns, '`dhcp`'`'`'`'`'`'`'

	Pakete mit diesem Protokoll.

**port** *nummer*

	Von oder zu diesem Port.

**host** *adresse*

	Von oder zu diesem Ger"at, auch ein Name geht.

# BEISPIELE

	sniffer

	sniffer dns -run host example.org

	sniffer tcp not port 80

	sniffer -w d:\web.pcap tcp -run wget http://example.org

# GRENZEN

**sniffer**
sieht nur Pakete, die wir senden, die f"ur uns und die f"ur alle.
Es beh"alt bis zu 4 MB an Paketen, bei mehr sagt es, wie viele verloren gingen.
Die Dateien enthalten alles, was nicht verschl"usselt war, auch Passw"orter.

# SIEHE AUCH

[ipconfig](ipconfig.md),
[netcat](netcat.md),
[ping](ping.md)

Retro-DOS - 31. Dezember 2026
