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

## Verbinden

Retro-DOS verbindet sich beim Start von selbst, und erneut, wenn die Verbindung
abbricht.
Mit welchen Netzen, steht wie unter Linux in der Datei
*wpa\_supplicant.conf*:

	country=DE
	network={
	    ssid="Name des Netzes"
	    psk="Passwort"
	}

Bis zu 16 Netze sind möglich.
Sie werden in dieser Reihenfolge versucht, oder zuerst die mit höherer
`priority=`.
`country`
legt die Funkregeln deines Landes fest.
Ein Netz ohne Passwort braucht
`key_mgmt=NONE`
statt
`psk`.

So legst du die Datei auf Laufwerk D: an:

	md d:\dos
	md d:\dos\etc
	copy a:\dos\etc\wpa_supplicant.conf d:\dos\etc
	edit d:\dos\etc\wpa_supplicant.conf
	wpa_cli reconfigure

Der letzte Befehl liest die Datei neu ein, siehe
[wpa\_cli](wpa_cli.md).

[ipconfig](ipconfig.md)
zeigt, ob die Verbindung steht, und
`dmesg -f wlan`,
was passiert ist.

# DATEIEN

*&#92;dos&#92;firmware*

> Firmware des WLAN-Chips.
> Der Kernel lädt sie beim Start.

*&#92;dos&#92;etc&#92;wpa\_supplicant.conf*

> Namen und Passwörter der Netze.
> Es zählt das erste Laufwerk ab C:, auf dem es die Datei gibt.
> Laufwerk A: kommt zuletzt, weil es Änderungen vergisst.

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

Retro-DOS verbindet sich mit offenen Netzen und solchen mit WPA2, aber nicht mit
denen, die nur WPA, WPA3, WEP oder EAP haben.
Auf dem Pi 400 muss das Netz für alle Pakete AES benutzen, nicht TKIP.
Wer diesen Computer benutzen kann, kann auch die Passwörter in der Datei lesen.

**iwlist**
hört nur zu und sendet nichts.
Darum fehlen vielleicht weit entfernte Netze, und versteckte Namen findet es nicht
heraus.
Es zeigt höchstens 64 Netze.

# SIEHE AUCH

[dmesg](dmesg.md),
[ipconfig](ipconfig.md),
[wpa\_cli](wpa_cli.md)

Retro-DOS - 31. Dezember 2026
