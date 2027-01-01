<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/reboot.md)

# NAME

**reboot** - start the computer again, maybe with another system

# SYNOPSIS

**reboot**
\[**-f**]
\[*partition*]
\[**tryboot**]

# DESCRIPTION

**reboot**
starts the Raspberry Pi again, as if you switched it off and on.
Everything that is only on drive A: is lost.

If there are several systems on the SD card or the USB stick, you can choose another one.
This choice only counts for the next start.
After that the usual system starts again.

Before restarting,
**reboot**
checks whether the files for it exist.
If a server of
[service](service.md)
is running, it asks it to end and waits for up to five seconds.

# OPTIONS

*partition*

> Start from the partition with this number, 1 to 62.
> It needs a FAT file system and its own
> *config.txt*.
> [df](df.md)
> shows the numbers.
> 0 is the same as no number.

**tryboot**

> The firmware reads
> *tryboot.txt*
> instead of
> *config.txt*.

**-f**

> Restart without checking or waiting for anything.

# EXIT STATUS

1

> The restart was not possible.

2

> An option is wrong.

# EXAMPLES

	reboot

	reboot 2

	reboot tryboot

# LIMITATIONS

The number does not choose between the SD card and a USB stick.
The firmware takes the first medium in its own order, which is in the setting
`BOOT_ORDER`
of its EEPROM.

**reboot**
only sees partitions with FAT32.
For others use
**-f**.

# SEE ALSO

[df](df.md),
[service](service.md)

Retro-DOS - January 1, 2027
