<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/netcat.md)

# NAME

**netcat** - send and receive data over the network

# SYNOPSIS

**netcat**
**-target**&nbsp;*address*&nbsp;*port*
\[*options*]  
**netcat**
**-listen**&nbsp;*port*
\[*options*]

# DESCRIPTION

**netcat**
connects to a program on another computer, or waits for a connection.
What you type is sent, and what arrives is shown.
With redirections
**netcat**
transfers files.
On other systems this program is usually called nc, but here that is the file
manager
[nc](nc.md).
**netcat**
comes from mTCP by Michael B. Brutman.

# OPTIONS

**-target** *address* *port*

> Connect to this
> *address*,
> a name also works.

**-listen** *port*

> Wait for a connection.

**-bin**

> Do not change the data.
> Necessary for all files that are not text.

**-telnet\_nl**

> End lines with two characters as for Telnet.

**-char**

> Send every key at once instead of whole lines.

**-noecho**

> Do not show what you type.

**-w** *seconds*

> Wait so long for more data after the end of the input.

**-nocorc**

> Keep our side open when the other one closes.

**-srcport** *port*

> Use this
> *port*
> on our side.

**-verbose**

> Show more messages.

**-help**

> Show the options.

# KEYS

Ctrl-Z, Alt-X

> End the input.
> With
> **-bin**
> only Alt-X.

Alt-E

> Show what you type, or not.

Alt-S

> Show how much was sent and received.

Alt-H

> Help.

Ctrl-C

> Quit.

# EXAMPLES

Receive a file, then send it from another computer with Retro-DOS:

	netcat -listen 5555 -bin > file.zip

	netcat -target 192.168.1.20 5555 -bin < file.zip

# LIMITATIONS

Nothing is encrypted.

# SEE ALSO

[host](host.md),
[ipconfig](ipconfig.md),
[sniffer](sniffer.md),
[wget](wget.md)

Retro-DOS - December 31, 2026
