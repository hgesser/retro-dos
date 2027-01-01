<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/ipconfig.md)

# NAME

**ipconfig** - show the network adapters and their addresses

# SYNOPSIS

**ipconfig**

# DESCRIPTION

**ipconfig**
shows for each network adapter:

Address

> The fixed address of the adapter.

PHY

> The chip that is connected to the cable.

Connection

> Speed, or none if the cable is missing.
> For a WLAN that is not connected, the reason.

Name

> Only for a WLAN: its name and the strength of the signal in dBm, see
> [iwlist](iwlist.md).

IP address, Netmask, Router

> The settings that the router gave us by DHCP.

DNS server

> Who is asked for names, see
> [host](host.md).

Packets

> How many packets were sent and received, and how many had errors.

The first adapter in the list is the one in use.
A cable has priority over a WLAN.
When it is connected or disconnected, Retro-DOS changes to the other one and gets a new
address.
Connections that are open at that moment end.

[iwlist](iwlist.md)
tells how to connect to a WLAN.

# EXIT STATUS

0

> There is a network adapter.

1

> No network adapter was found.

2

> **ipconfig**
> has no parameters.

# LIMITATIONS

The addresses cannot be set by hand.

# SEE ALSO

[arp](arp.md),
[host](host.md),
[iwlist](iwlist.md),
[ping](ping.md)

Retro-DOS - December 31, 2026
