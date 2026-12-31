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

IP address, Netmask, Router

> The settings that the router gave us by DHCP.

DNS server

> Who is asked for names, see
> [host](host.md).

Packets

> How many packets were sent and received, and how many had errors.

# EXIT STATUS

0

> There is a network adapter.

1

> No network adapter was found.

2

> **ipconfig**
> has no parameters.

# LIMITATIONS

Retro-DOS uses the network socket.
There is no WLAN yet, and the addresses cannot be set by hand.

# SEE ALSO

[arp](arp.md),
[host](host.md),
[ping](ping.md)

Retro-DOS - December 31, 2026
