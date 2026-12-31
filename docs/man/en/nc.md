<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/nc.md)

# NAME

**nc** - manage files in two panels

# SYNOPSIS

**nc**
\[*directory*
\[*directory*]]

# DESCRIPTION

**nc**
is a file manager in the style of Norton Commander.
It shows two directories next to each other.
Copying and moving goes from one side to the other.
At the bottom you can type commands as usual.

With one or two directories
**nc**
starts there.
The language follows the variable
`LANG`.

# KEYS

Tab

> Change to the other panel.

Enter

> Open a directory or start a program.

Ins

> Mark a file.

\+, -, \*

> Mark files by a pattern, unmark them, reverse the marks.

F1

> Help.

F2

> User menu.

F3, F4

> View or edit a file.

F5, F6

> Copy or move.

F7, F8

> Create a directory, delete.

F9

> Menu.

F10

> Quit.

Alt-F1, Alt-F2

> Choose the drive on the left or right.

Alt-F7

> Find files.

Alt-F8

> Earlier commands.

Alt-F10

> Tree of the directories.

Alt with a letter

> Go to a name.

Ctrl-O

> Hide the panels.

Shift-F9

> Settings, for example for hidden files.

# FILES

*a:&#92;dos&#92;ncn.ini*

> Settings, saved when you quit.

*a:&#92;dos&#92;ncn.mnu*

> User menu.

*a:&#92;dos&#92;ncn.ext*

> Which program opens which files.

# EXAMPLES

	nc a:\dos c:\

# LIMITATIONS

There is no mouse, no network and no way to look into archives.
For programs that send data over the network, which are often also called nc,
see
[netcat](netcat.md).

# SEE ALSO

[copy](copy.md),
[edit](edit.md),
[move](move.md)

Retro-DOS - December 31, 2026
