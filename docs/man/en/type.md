<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/type.md)

# NAME

**type** - show a text file

# SYNOPSIS

**type**
*file*

# DESCRIPTION

**type**
is a command of COMMAND.COM.
It shows the content of the text
*file*.
Ctrl-C cancels the output.
[less](less.md)
and
[more](more.md)
show long texts page by page.

# EXAMPLES

	type a:\autoexec.bat

	type list.txt | sort

# LIMITATIONS

**type**
stops at the character Ctrl-Z, which marks the end of old text files.
Umlauts and other special characters only look right in the character set 437
of DOS, not in UTF-8.
The name must not contain
`*`
or
`?`.

# SEE ALSO

[copy](copy.md),
[edit](edit.md),
[less](less.md),
[more](more.md)

Retro-DOS - December 31, 2026
