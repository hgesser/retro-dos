<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/service.md)

# NAME

**service** - start servers when somebody connects

# SYNOPSIS

**service**  
**service**
*port&nbsp;program*
\[*options*]  
**service**
*port*
**off**

# DESCRIPTION

**service**
connects a
*port*
with a server, for example with
[httpserv](httpserv.md)
or
[sshd](sshd.md).
When somebody connects to this port, the kernel starts the
*program*
with its
*options*.
It runs on the second core of the processor, so you can go on working with other
programs meanwhile.
When nobody comes any more the program ends, and the kernel waits for the next visitor.

The program starts in the directory where
**service**
was called, and with the variables from that time, for example
`HOME`
and
`PATH`.
It has no screen and no keyboard.
Its messages are shown by
[dmesg](dmesg.md).

Without parameters
**service**
shows all services: whether their program is running, and who is connected.

Retro-DOS forgets the services when it is switched off.
To have them always, write the commands into
*autoexec.bat*.

# OPTIONS

*port*

> Number of the port, 1 to 65535.
> Web servers usually have 80, SSH servers 22.

*program*

> The server, found in the same way as at the prompt.

**off**

> Remove the service of this port.
> If its program is running it ends.

# EXIT STATUS

0

> Everything worked.

1

> The service could not be added or removed.

2

> An option is wrong.

# EXAMPLES

	service 80 httpserv -doc_root d:\www

	service 80 off

	service 22 sshd

# LIMITATIONS

Only the program of one service can run at a time.
Whoever connects to another one waits for up to ten seconds, then the connection is
refused.
**httpserv**
ends early when others are waiting.

There can be up to eight services.
Only programs that listen on a port and end by themselves are useful as services.
Programs for MS-DOS do not work.

A program that hangs without calling the system cannot be ended, only by switching off.

# SEE ALSO

[dmesg](dmesg.md),
[httpserv](httpserv.md),
[ipconfig](ipconfig.md),
[sshd](sshd.md)

Retro-DOS - December 31, 2026
