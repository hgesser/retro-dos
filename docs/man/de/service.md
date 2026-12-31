<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/service.md)

# NAME

**service** - Server starten, wenn sich jemand verbindet

# ÜBERSICHT

**service**  
**service**
*port programm*
\[*optionen*]  
**service**
*port*
**off**

# BESCHREIBUNG

**service**
verbindet einen
*port*
mit einem Server, zum Beispiel mit
[httpserv](httpserv.md)
oder
[sshd](sshd.md).
Wenn sich jemand mit diesem Port verbindet, startet der Kernel das
*programm*
mit seinen
*optionen*.
Es läuft auf dem zweiten Kern des Prozessors, du kannst also währenddessen mit anderen
Programmen weiterarbeiten.
Kommt niemand mehr, endet das Programm, und der Kernel wartet auf den nächsten Besuch.

Das Programm startet in dem Verzeichnis, in dem
**service**
aufgerufen wurde, und mit den Variablen von diesem Zeitpunkt, zum Beispiel
`HOME`
und
`PATH`.
Es hat keinen Bildschirm und keine Tastatur.
Seine Meldungen zeigt
[dmesg](dmesg.md).

Ohne Parameter zeigt
**service**
alle Dienste: ob ihr Programm gerade läuft und wer verbunden ist.

Beim Ausschalten vergisst Retro-DOS die Dienste.
Sollen sie immer da sein, schreib die Befehle in die
*autoexec.bat*.

# OPTIONEN

*port*

> Nummer des Ports, 1 bis 65535.
> Webserver haben üblicherweise 80, SSH-Server 22.

*programm*

> Der Server, er wird genauso gesucht wie an der Eingabeaufforderung.

**off**

> Den Dienst dieses Ports entfernen.
> Läuft sein Programm gerade, wird es beendet.

# RÜCKGABEWERT

0

> Alles hat geklappt.

1

> Der Dienst ließ sich nicht eintragen oder entfernen.

2

> Eine Option ist falsch.

# BEISPIELE

	service 80 httpserv -doc_root d:\www

	service 80 off

	service 22 sshd

# EINSCHRÄNKUNGEN

Es kann immer nur das Programm eines Dienstes laufen.
Wer sich mit einem anderen verbindet, wartet bis zu zehn Sekunden, dann wird die
Verbindung abgewiesen.
**httpserv**
endet früher, wenn andere warten.

Es sind bis zu acht Dienste möglich.
Sinnvoll sind nur Programme, die auf einem Port warten und von selbst enden.
Programme für MS-DOS gehen nicht.

Ein Programm, das hängt und das System nicht mehr aufruft, lässt sich nicht beenden,
sondern nur durch Ausschalten.

# SIEHE AUCH

[dmesg](dmesg.md),
[httpserv](httpserv.md),
[ipconfig](ipconfig.md),
[sshd](sshd.md)

Retro-DOS - 31. Dezember 2026
