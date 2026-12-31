<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/del.md)

# NAME

**del**,
**erase** - delete files

# SYNOPSIS

**del**
*file*

# DESCRIPTION

**del**
is a command of COMMAND.COM.
It deletes the
*file*.
The name can contain
`*`
and
`?`.
A directory means all files in it.

If all files of a directory would be deleted,
**del**
asks first.
In all other cases it does not ask.

There is no way to get a deleted file back.

# EXAMPLES

	del letter.txt

	del c:\temp\*.bak

# LIMITATIONS

**del**
skips hidden files and directories.
To delete a directory, use
[rd](rd.md).

# SEE ALSO

[rd](rd.md)

Retro-DOS - December 31, 2026
