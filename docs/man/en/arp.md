<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/arp.md)

# NAME

**arp** - show which network adapter has an IP address

# SYNOPSIS

**arp**
\[*address*]

# DESCRIPTION

Devices in the same network find each other by the address of their network
adapter.
**arp**
shows the addresses that Retro-DOS knows so far.
With an
*address*
it asks the network for the adapter that has it.
The
*address*
can also be a name.

# EXIT STATUS

0

> The adapter is known, or the list was shown.

1

> There was no answer, or there is no network.

2

> Too many parameters.

# EXAMPLES

	arp

	arp 192.168.1.1

# LIMITATIONS

**arp**
only finds devices in the same network, not behind a router.

# SEE ALSO

[host](host.md),
[ipconfig](ipconfig.md),
[ping](ping.md)

Retro-DOS - December 31, 2026
