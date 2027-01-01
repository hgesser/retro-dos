<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/iwlist.md)

# NAME

**iwlist** - WLANs in der Umgebung zeigen

# ÜBERSICHT

**iwlist**
\[**scan**]

# BESCHREIBUNG

**iwlist**
sucht etwa 5 Sekunden lang nach WLANs und listet sie auf, das stärkste zuerst.
Das Wort
**scan**
ändert nichts, es ist nur erlaubt, weil Linux es braucht.

Die Spalten sind:

Signal

> Stärke in dBm.
> Je näher an 0, desto besser: -50 ist sehr gut, unter -80 ist kaum noch eine
> Verbindung möglich.

Kanal

> Nummer des Kanals.

GHz

> Das Frequenzband, 2.4 oder 5.

Verschlüsselung

> `WPA2`
> und
> `WPA3`
> brauchen ein Passwort.
> Steht
> `EAP`
> dahinter, hat jeder einen Benutzernamen.
> `WEP`
> und
> `WPA`
> sind alt und nicht sicher,
> `OWE`
> verschlüsselt ohne Passwort.

Adresse

> Adresse des Zugangspunkts.
> Ein Netz mit mehreren davon steht mehrmals in der Liste.

Name

> Name des Netzes (SSID).
> Für Zeichen, die der Bildschirm nicht hat, steht ein Fragezeichen.

# DATEIEN

*&#92;dos&#92;firmware*

> Firmware des WLAN-Chips.
> Der Kernel lädt sie beim Start.

# RÜCKGABEWERT

0

> Die Suche hat geklappt, auch wenn es keine Netze gibt.

1

> Es gibt keinen WLAN-Chip, seine Firmware fehlt, oder er antwortet nicht.

2

> Falsche Parameter.

# BEISPIELE

	iwlist

	iwlist | find "WPA2"

# GRENZEN

Retro-DOS kann sich noch nicht mit einem WLAN verbinden.

**iwlist**
hört nur zu und sendet nichts.
Darum fehlen vielleicht weit entfernte Netze, und versteckte Namen findet es nicht
heraus.
Es zeigt höchstens 64 Netze.

# SIEHE AUCH

[dmesg](dmesg.md),
[ipconfig](ipconfig.md)

Retro-DOS - 31. Dezember 2026
