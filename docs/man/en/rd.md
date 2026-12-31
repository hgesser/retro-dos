<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/rd.md)

# NAME

**rd**,
**rmdir** - delete an empty directory

# SYNOPSIS

**rd**
*path*

# DESCRIPTION

**rd**
is a command of COMMAND.COM.
It deletes the directory
*path*.
The directory must be empty, and it must not be the current directory of its
drive.

# EXAMPLES

	del c:\old\*.*

	rd c:\old

# LIMITATIONS

Hidden files also count, but
[dir](dir.md)
does not show them. macOS often creates some.
[nc](nc.md)
can show hidden files.

# SEE ALSO

[cd](cd.md),
[del](del.md),
[md](md.md)

Retro-DOS - December 31, 2026
