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

# FILES

*&#92;dos&#92;firmware*

> Firmware of the WLAN chip.
> The kernel loads it when it starts.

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

Retro-DOS cannot connect to a WLAN yet.

**iwlist**
only listens and sends nothing.
So it may miss networks that are far away, and it does not find out hidden names.
It shows at most 64 networks.

# SEE ALSO

[dmesg](dmesg.md),
[ipconfig](ipconfig.md)

Retro-DOS - December 31, 2026
