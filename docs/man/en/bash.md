<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/bash.md)

# NAME

**bash** - command line and scripts as in Unix

# SYNOPSIS

**bash**
\[*script*&nbsp;\[*parameters*]]  
**bash**
**-c**&nbsp;*commands*

# DESCRIPTION

**bash**
is the shell of Linux.
Without parameters it reads commands from the keyboard until
**exit**.
It can also run scripts:
variables, loops, functions, arrays, patterns and calculations work as in Linux.
It is in
*a:&#92;dos&#92;unix*
and is always in English.

## Paths

The backslash protects characters in
**bash**,
so write paths with a slash:
`a:/dos`.
In
`PATH`
both
`;`
and
`:`
separate the directories.
Other programs get it in the form of DOS.

## Commands

Every program can be started, also without
*.com*,
*.exe*
or
*.bat*.
A file is a script if its first line begins with
`#!`.

At the keyboard there are also
**dir**, **copy**, **move**, **ren**, **del**, **md**, **rd**
and
**cls**
of COMMAND.COM.
Scripts do not have them.

**ls**, **cp**, **grep**, **sed**
and many other commands of Unix come from
[busybox](busybox.md).
In
**bash**
they are found before those of DOS, so
**sort**
and
**find**
are the ones from Unix.
**command /c sort**
starts the one from DOS, and so do batch files.

## Keys

Up, Down

> Earlier lines.

Page Up, Page Down

> Earlier lines that begin like this one.

Ctrl-R

> Search in earlier lines, again for the next one.

Tab

> Complete names of programs, files and variables as far as all agree, and show them.
> Once more, and it goes through them one after the other, Shift+Tab goes back.

Ctrl+Left, Ctrl+Right

> One word back or forward.

Ctrl-W, Ctrl-K

> Delete the word before the cursor, or everything after it.
> Ctrl-Y inserts it again.

Esc

> Delete the line.

Ctrl-X Ctrl-E

> Edit the line in
> [vim](vim.md).

Ctrl-L

> Clear the screen.

**!!**
is the last command,
**!$**
its last word, and
**history**
shows all of them.
**exit**
keeps the lines for the next time, switching the computer off does not.
**history -a**
writes them at once.
A line that begins with a space is not kept, and neither is one that only repeats the line
before it.
`HISTCONTROL=`
in
*.bashrc*
changes that.

Other keys can be set in
*.inputrc*,
and
**bind -p**
lists all of them.
**set -o vi**
changes to the keys of vi.
**complete**
defines what Tab suggests for a command.

## What is different from Linux

Only one program runs at a time.

In
`a` | `b`
the first program runs to its end, then the second one starts.

`&`
at the end of a command does not put it into the background, but waits for it.

`<(command)`
runs the command to its end first.
Its output goes to a temporary file, and the other program gets the name of it.
The command in
`>(command)`
runs when the other one has written everything.
**bash**
deletes these files itself.
They are in
*a:&#92;*,
or in the directory in
`TMPDIR`.

There are no
**jobs**, **fg**
and
**bg**.

Lines in files end as in DOS.
**bash**
reads both kinds and ignores the character &#92;r.

Programs get at most 4096 characters of variables.

# OPTIONS

**-c** *commands*

> Execute these commands and end.

**-n**

> Only check the script for errors.

**-x**

> Show every command before it is executed.

**-e**

> End after the first command that fails.

**--version**

> Show the version.

# FILES

*a:&#92;dos&#92;etc&#92;bash.bashrc*

> Read at the start, if the commands come from the keyboard.

*.bashrc*

> After that, in the directory
> `HOME`.
> Without this variable it is
> *c:/*,
> *d:/*
> or
> *a:/*,
> the first one that exists.

*.bash\_history*

> The earlier lines, in the same directory.

*a:&#92;dos&#92;etc&#92;inputrc*

> The usual keys.

*.inputrc*

> Keys of your own, in the directory
> `HOME`.

# EXIT STATUS

That of the last command, or the one given to
**exit**.

# EXAMPLES

Count to three:

	for i in 1 2 3; do echo $i; done

One command from COMMAND.COM:

	bash -c "echo $((6 * 7))"

**help**
lists all commands inside of
**bash**,
**help for**
explains one.

# SEE ALSO

[busybox](busybox.md),
[command](command.md),
[path](path.md),
[vim](vim.md)

Retro-DOS - January 2, 2027
