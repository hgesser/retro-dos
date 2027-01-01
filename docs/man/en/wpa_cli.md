<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/wpa_cli.md)

# NAME

**wpa\_cli** - connect to a WLAN again

# SYNOPSIS

**wpa\_cli**
**reconfigure**

# DESCRIPTION

**wpa\_cli**
ends the connection to the WLAN, reads
*wpa\_supplicant.conf*
again and connects to one of the networks in there.
So changes to this file do not need a restart.
[iwlist](iwlist.md)
describes the file.

**wpa\_cli**
waits until there is a connection, or until no network has worked, and then tells
why.
Retro-DOS goes on trying after that, also when you stop
**wpa\_cli**
with Ctrl-C.

# FILES

*&#92;dos&#92;etc&#92;wpa\_supplicant.conf*

> Names and passwords of the networks, on the first drive from C: on that has this file.

# EXIT STATUS

0

> Connected.

1

> No connection, or WLAN is not ready.

2

> Wrong parameters.

# EXAMPLES

	edit d:\dos\etc\wpa_supplicant.conf

	wpa_cli reconfigure

# LIMITATIONS

The program of the same name on Linux knows many more commands.

# SEE ALSO

[dmesg](dmesg.md),
[ipconfig](ipconfig.md),
[iwlist](iwlist.md)

Retro-DOS - December 31, 2026
