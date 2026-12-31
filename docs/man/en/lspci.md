<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/lspci.md)

# NAME

**lspci** - list the devices on the PCI bus

# SYNOPSIS

**lspci**
\[**-n**&nbsp;|&nbsp;**-nn**]

# DESCRIPTION

**lspci**
shows the devices on the PCI bus with their kind, vendor and name.
On the Raspberry Pi these are only a few, such as the controller for USB.

# OPTIONS

**-n**

> Show numbers instead of names.

**-nn**

> Show both.

# FILES

*a:&#92;dos&#92;pci.ids*

> Names of vendors and devices.

# EXIT STATUS

0

> There are devices.

1

> No device was found.

2

> An option is wrong.

# SEE ALSO

[lsusb](lsusb.md)

Retro-DOS - December 31, 2026
