<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/dmesg.md)

# NAME

**dmesg** - show the messages of the kernel

# SYNOPSIS

**dmesg**
\[**-x**]
\[**-l**&nbsp;*level*\[,...]]
\[**-f**&nbsp;*subsystem*\[,...]]

# DESCRIPTION

At boot, and when devices come and go, the kernel writes messages into a buffer.
**dmesg**
shows them.
Each line starts with the time in seconds since power-on and the subsystem,
the part of the kernel that has written the message.

There are four levels.
All of them appear on the serial ports, too, but only some on the screen:

	*Level*    *Screen*  *Meaning*  
	notice     no        information  
	verbose    yes       information that you should see at once  
	warn       yes       something does not work, shown in yellow  
	crit       yes       something important does not work, shown in red

While a program is running, new messages wait until COMMAND.COM shows its prompt.
**dmesg**
already knows them before that.

What programs on the second core print, and which services start, is only shown by
**dmesg**,
see
[service](service.md).
Problems with them appear like all others.

# OPTIONS

**-l** *level*

> Only messages of this level.
> Several levels are separated by commas.

**-f** *subsystem*

> Only messages of this subsystem, also several with commas:
> `core`,
> `drives`,
> `memory`,
> `network`,
> `pci`,
> `screen`,
> `sd`,
> `serial`,
> `service`,
> `system`,
> `usb`
> and
> `wlan`.
> Programs that run on the second core of the processor have their own name here, see
> [service](service.md).

**-x**

> Also show the level of each message.

# EXIT STATUS

0

> There are messages.

1

> No message matches.

2

> An option is wrong.

# EXAMPLES

	dmesg | less

	dmesg -l warn,crit

	dmesg -x -f usb,drives

	dmesg > d:\boot.txt

# LIMITATIONS

The buffer keeps the last 256 messages.
Colors only appear on the screen, not in files and pipes.
The address from the network and the time from
[ntpdate](ntpdate.md)
are not in the buffer.

# SEE ALSO

[df](df.md),
[ipconfig](ipconfig.md),
[less](less.md),
[lspci](lspci.md),
[lsusb](lsusb.md)

Retro-DOS - December 31, 2026
