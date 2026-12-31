<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/keyb.md)

# NAME

**keyb** - show or change the keyboard layout

# SYNOPSIS

**keyb**
\[*layout*&nbsp;\[*number*&nbsp;|&nbsp;*vendor*:*product*]]

# DESCRIPTION

**keyb**
tells Retro-DOS which characters are printed on the keys of a USB keyboard.
The new layout is valid at once, until the power goes off.
There are these layouts:

**us**

> United States, valid after booting

**uk**

> United Kingdom, also
> **gb**

**gr**

> Germany, also
> **de**

**fr**

> France

Without parameters,
**keyb**
lists the connected keyboards and their layouts.

## Several keyboards

Every keyboard has a layout of its own.

**keyb gr**

> All keyboards, also those that are connected later.

**keyb fr 2**

> Only keyboard 2 in the list.
> It keeps this layout when you remove it and connect it again, until the power goes off.

**keyb fr 046d:c31c**

> All keyboards with this vendor and product, also those that are connected later.
> The list shows these numbers, and so does
> [lsusb](lsusb.md).
> This is the right way for
> *a:&#92;autoexec.bat*.

A layout for all keyboards replaces the others, so it has to come first.
The receiver of a wireless mouse can be in the list, too, because it could also
work with a keyboard.

As long as a German keyboard has the layout
**us**,
the y in
**keyb**
is on the key Z.

# KEYS

AltGr

> The third character on a key.
> Ctrl and Alt together do the same.
> If the key has none, and with the layouts
> **us**
> and
> **uk**,
> AltGr works like Alt.

Ctrl-Alt-F1

> Switch this keyboard to the American layout.

Ctrl-Alt-F2

> Back to its own layout.

Accents such as ^ wait for the next letter: ^ and then e becomes ê.
With Space or a second ^ the accent itself appears.

# EXIT STATUS

0

> The layout is set, or the list was shown.

1

> There is no keyboard with this number, or there are too many rules.

2

> A parameter is wrong.

# EXAMPLES

German keyboards, but a French one of a certain type, in
*a:&#92;autoexec.bat*:

	keyb gr

	keyb fr 046d:c31c

# LIMITATIONS

Code page 437 has no characters for the euro sign, the section sign and the
superscript 3, so these keys do nothing.
A terminal on the serial port has its own layout,
**keyb**
does not change it.
At most 16 keyboards and models can have a layout of their own.
Two keyboards of the same model keep theirs only at the same USB port.

# SEE ALSO

[command](command.md),
[lsusb](lsusb.md)

Retro-DOS - December 31, 2026
