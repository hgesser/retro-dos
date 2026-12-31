<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/command.md)

# NAME

**command** - the command interpreter of Retro-DOS

# SYNOPSIS

**command**
\[**/c**&nbsp;*command*&nbsp;|&nbsp;**/p**&nbsp;\[**/d**]]

# DESCRIPTION

COMMAND.COM reads commands from the keyboard or from a batch file and runs them.
It starts together with Retro-DOS and first runs
*autoexec.bat*.
It looks for this file in the root directories of all drives, beginning with C:, and
takes the first one that it finds.
Only if there is none, it takes the one on A:, which forgets changes.
[dmesg](dmesg.md)
shows which one it was.

Some commands are part of COMMAND.COM:
[call](call.md),
[cd](cd.md),
[cls](cls.md),
[color](color.md),
[copy](copy.md),
[date](date.md),
[del](del.md),
[dir](dir.md),
[echo](echo.md),
[exit](exit.md),
[goto](goto.md),
[if](if.md),
[md](md.md),
[move](move.md),
[path](path.md),
[pause](pause.md),
[prompt](prompt.md),
[rd](rd.md),
[rem](rem.md),
[ren](ren.md),
[set](set.md),
[shift](shift.md),
[time](time.md),
[type](type.md)
and
[ver](ver.md).
Everything else is the name of a program or a batch file.
COMMAND.COM looks for it in the current directory and then in those of
[path](path.md).
Without an extension it tries
*.com*,
*.exe*
and
*.bat*,
in this order.
Programs for MS-DOS run in
[x86](x86.md).

A letter with a colon, such as
`c:`,
changes the current drive.
Upper and lower case make no difference.
Names with spaces belong in quotation marks.

Redirections and pipes:

`> file`

> Write the output to this file, an existing one is replaced.

`>> file`

> Append the output to this file.

`< file`

> Read the input from this file.

`a | b`

> The output of a becomes the input of b.
> First a runs to its end, then b starts.
> In between the data is in a file in the directory
> `TEMP`,
> or on drive A:.

Batch files are text files with one command per line.
In front of a command
`@`
means that it is not shown.
A line that begins with a colon is a label for
[goto](goto.md).
These are replaced before a line is executed:

`%0`

> Name of the batch file.

`%1`

> Its first parameter, and so on up to
> `%9`.

`%NAME%`

> Value of the variable NAME.

`%%`

> A single percent sign.

# OPTIONS

**/c** *command*

> Run only this command and then quit.
> Here
> `%NAME%`
> works, too.

**/p**

> Run
> *autoexec.bat*
> and stay forever,
> [exit](exit.md)
> does not end this COMMAND.COM.
> Retro-DOS starts the first one in this way.

**/p /d**

> The same without
> *autoexec.bat*.

# KEYS

Left, Right

> Move the cursor.

Home, End

> Go to the beginning or end of the line.

Backspace, Del

> Delete the character in front of the cursor or under it.

Up, Down

> Earlier lines, up to 32.

Tab, Shift-Tab

> Complete a name, next or previous match.
> The first word becomes a program from the current directory or from
> `PATH`,
> a word after
> [man](man.md)
> the name of a page, any other a file or directory.

Esc

> Clear the line.

Ctrl-C

> Cancel a command or program.

# FILES

*c:&#92;autoexec.bat*

> Commands that run at startup, also on D: and so on.

*a:&#92;autoexec.bat*

> The same if no other drive has this file.

# EXAMPLES

	dir a:\dos | sort > list.txt

	command /c dir c:\

	copy a:\autoexec.bat d:\

# SEE ALSO

[dmesg](dmesg.md),
[exit](exit.md),
[if](if.md),
[man](man.md),
[path](path.md),
[set](set.md),
[x86](x86.md)

Retro-DOS - December 31, 2026
