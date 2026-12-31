<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/cd.md)

# NAME

**cd**,
**chdir** - show or change the current directory

# SYNOPSIS

**cd**
\[*path*]  
**cd**
*drive*:

# DESCRIPTION

**cd**
is a command of COMMAND.COM.
It changes to the directory
*path*.
Without a
*path*
it shows the current directory.

Every drive has its own current directory.
**cd**
with a different drive in the
*path*
changes the directory of that drive, but not the current drive.
To change the drive, type its letter with a colon, for example
`c:`.

`..`
is the directory above.
The space before
`..`
and
`\`
can be missing.

# EXAMPLES

	cd \dos

	cd ..

	cd "c:\my files"

Change to a directory on another drive:

	c:

	cd \games

# SEE ALSO

[dir](dir.md),
[md](md.md),
[rd](rd.md)

Retro-DOS - December 31, 2026
