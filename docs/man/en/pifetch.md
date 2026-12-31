<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/pifetch.md)

# NAME

**pifetch** - show what computer this is

# SYNOPSIS

**pifetch**
\[**-n**]

# DESCRIPTION

**pifetch**
shows the most important facts about the computer next to a logo:

System

> Name and version of the system.

Model

> Which Raspberry Pi this is, and the revision of its board.

Processor, Cores

> The chip and the type of its cores, how many there are and how many Retro-DOS uses.

Clock

> How fast the processor is running at this moment.
> If it could run faster, the highest clock is shown, too.

Temperature

> Temperature of the processor.

Memory

> Size of the whole memory, and how much of the part for large programs is free.

Screen

> Size of the picture in pixels.
> It is missing if there is no screen.

Uptime

> Time since the computer was switched on.

Network

> IP address and speed of the network adapter.

Drive

> Medium, used space and size of each drive.

Values that the computer does not tell are missing.

# OPTIONS

**-n**

> Without the logo.

# EXIT STATUS

0

> Everything is OK.

1

> The kernel is older than this program.

2

> An option is wrong.

# EXAMPLES

	pifetch

	pifetch -n > d:\pi.txt

# LIMITATIONS

Colors only appear on the screen, not in files and pipes.

# SEE ALSO

[df](df.md),
[dmesg](dmesg.md),
[ipconfig](ipconfig.md),
[lspci](lspci.md),
[lsusb](lsusb.md)

Retro-DOS - December 31, 2026
