<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/iwlist.md)

# NAME

**iwlist** - show the WLANs nearby

# SYNOPSIS

**iwlist**
\[**scan**]

# DESCRIPTION

**iwlist**
looks for WLANs for about 5 seconds and lists them, the strongest one first.
The word
**scan**
changes nothing, it is only there because Linux needs it.

The columns are:

Signal

> Strength in dBm.
> The closer to 0, the better: -50 is very good, below -80 a connection is hardly
> possible.

Channel

> Number of the channel.

GHz

> The frequency band, 2.4 or 5.

Encryption

> `WPA2`
> and
> `WPA3`
> need a password.
> With
> `EAP`
> at the end, everybody has a user name.
> `WEP`
> and
> `WPA`
> are old and not secure,
> `OWE`
> encrypts without a password.

Address

> Address of the access point.
> A network with several of them is in the list several times.

Name

> Name of the network (SSID).
> Characters that the screen does not have are shown as a question mark.

## Connecting

Retro-DOS connects by itself when it starts, and again when the connection is lost.
The file
*wpa\_supplicant.conf*
tells to which networks, as on Linux:

	country=DE
	network={
	    ssid="name of the network"
	    psk="password"
	}

There can be up to 16 networks.
They are tried in this order, or those with a higher
`priority=`
first.
`country`
sets the rules for radio in your country.
A network without a password needs
`key_mgmt=NONE`
instead of
`psk`.

To create the file on drive D:, type these commands:

	md d:\dos
	md d:\dos\etc
	copy a:\dos\etc\wpa_supplicant.conf d:\dos\etc
	edit d:\dos\etc\wpa_supplicant.conf
	wpa_cli reconfigure

The last one reads the file again, see
[wpa\_cli](wpa_cli.md).

[ipconfig](ipconfig.md)
shows whether the connection works, and
`dmesg -f wlan`
what has happened.

# FILES

*&#92;dos&#92;firmware*

> Firmware of the WLAN chip.
> The kernel loads it when it starts.

*&#92;dos&#92;etc&#92;wpa\_supplicant.conf*

> Names and passwords of the networks.
> The first drive from C: on that has this file counts.
> Drive A: comes last, because it forgets changes.

# EXIT STATUS

0

> The search has worked, even if there are no networks.

1

> There is no WLAN chip, its firmware is missing, or it does not answer.

2

> Wrong parameters.

# EXAMPLES

	iwlist

	iwlist | find "WPA2"

# LIMITATIONS

Retro-DOS connects to open networks and to those with WPA2, but not to those that only
have WPA, WPA3, WEP or EAP.
On the Pi 400, the network has to use AES for all packets, not TKIP.
Everybody who can use this computer can read the passwords in the file.

**iwlist**
only listens and sends nothing.
So it may miss networks that are far away, and it does not find out hidden names.
It shows at most 64 networks.

# SEE ALSO

[dmesg](dmesg.md),
[ipconfig](ipconfig.md),
[wpa\_cli](wpa_cli.md)

Retro-DOS - December 31, 2026
