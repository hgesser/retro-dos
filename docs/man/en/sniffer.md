<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/sniffer.md)

# NAME

**sniffer** - show the packets on the network

# SYNOPSIS

**sniffer**
\[*options*]
\[*filter*]
\[**-run**&nbsp;*command*]

# DESCRIPTION

**sniffer**
shows what goes over the network adapter: time, protocol, sender, receiver and
number of bytes.
Press q, Esc or Ctrl-C to quit.

Only one program can run at a time.
To see the packets of another one, let
**sniffer**
start it with
**-run**.
They are shown when it has finished.

The files that
**sniffer**
writes have the format pcap.
Wireshark and tcpdump can read them.

# OPTIONS

**-x**

> Show the contents of the packets, too.

**-w** *file*

> Write the packets to a
> *file*.

**-r** *file*

> Show the packets of such a
> *file*.

**-n** *count*

> Stop after so many packets.

**-s** *size*

> Keep only so many bytes of each packet.

**-q**

> Do not show packets, only write them.

**-run** *command*

> Capture while this
> *command*
> runs.
> This must be the last option, after the filter.

The filter selects packets.
If there are several conditions, all of them must be true.
`not`
reverses the next one.

`arp`, '`ip, '`ip6, '`icmp, '`tcp, '`udp, '`dns, '`dhcp`'`'`'`'`'`'`'

	Packets with this protocol.

**port** *number*

	From or to this port.

**host** *address*

	From or to this device, a name also works.

# EXAMPLES

	sniffer

	sniffer dns -run host example.org

	sniffer tcp not port 80

	sniffer -w d:\web.pcap tcp -run wget http://example.org

# LIMITATIONS

**sniffer**
only sees packets that we send, those for us and those for everybody.
It keeps up to 4 MB of packets, if there are more it tells how many were lost.
The files contain everything that was not encrypted, also passwords.

# SEE ALSO

[ipconfig](ipconfig.md),
[netcat](netcat.md),
[ping](ping.md)

Retro-DOS - December 31, 2026
