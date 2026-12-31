<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/ping.md)

# NAME

**ping** - test whether a device answers

# SYNOPSIS

**ping**
\[**-n**&nbsp;*count*]
\[**-l**&nbsp;*size*]
*address*

# DESCRIPTION

**ping**
sends small packets to a device in the network and measures how long the
answers take.
The
*address*
can also be a name.
In the end it shows the shortest, longest and average time.

Not every device answers.
So if there is no answer, it can still be reachable.

# OPTIONS

**-n** *count*

> Number of packets, 4 if not given.

**-l** *size*

> Bytes in each packet, 32 if not given.

# EXIT STATUS

0

> At least one answer has arrived.

1

> There was no answer, or there is no network.

2

> An option is wrong.

# EXAMPLES

	ping 192.168.1.1

	ping -n 10 example.org

# SEE ALSO

[arp](arp.md),
[host](host.md),
[ipconfig](ipconfig.md)

Retro-DOS - December 31, 2026
