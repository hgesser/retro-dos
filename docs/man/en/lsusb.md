<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/lsusb.md)

# NAME

**lsusb** - list the USB devices

# SYNOPSIS

**lsusb**
\[**-t**]

# DESCRIPTION

**lsusb**
shows all USB devices with their vendor and name, also those that were plugged
in just now.

# OPTIONS

**-t**

> Show a tree: which device is on which port, its kind and its speed.

# FILES

*a:&#92;dos&#92;usb.ids*

> Names of vendors and devices.

# EXIT STATUS

0

> There are devices.

1

> No device was found.

2

> An option is wrong.

# SEE ALSO

[df](df.md),
[lspci](lspci.md)

Retro-DOS - December 31, 2026
