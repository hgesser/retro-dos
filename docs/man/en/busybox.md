<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/busybox.md)

# NAME

**busybox** - commands from Unix: ls, grep, sed, awk and others

# SYNOPSIS

*command*
\[*options*]
\[*files*]  
**busybox**
*command*
\[*options*]
\[*files*]

# DESCRIPTION

**busybox**
is one program with many commands from the world of Unix.
It is in
*a:&#92;dos&#92;unix*
and is always in English.

For each command there is a small file with a link to it, for example
*ls.com*.
So
**ls**
works like a program of its own.
**ls --help**
explains its options, and this works for nearly every command.

## Files and directories

**cat**, **chmod**, **cp**, **dd**, **du**, **find**, **ls**, **mkdir**, **mktemp**, **mv**, **rm**, **rmdir**, **split**, **stat**,
**touch**, **tree**, **truncate**

## Texts

**awk**, **comm**, **cut**, **diff**, **dos2unix**, **egrep**, **expand**, **fgrep**, **fold**, **grep**, **head**, **nl**,
**paste**, **patch**, **rev**, **sed**, **shuf**, **sort**, **tac**, **tail**, **tee**, **tr**, **unexpand**, **uniq**,
**unix2dos**, **wc**

## Bytes and checksums

**base64**, **cksum**, **cmp**, **hexdump**, **md5sum**, **od**, **sha1sum**, **sha256sum**, **strings**, **xxd**

## For scripts

**basename**, **bc**, **clear**, **date**, **dirname**, **echo**, **env**, **expr**, **false**, **id**, **printenv**, **printf**,
**pwd**, **readlink**, **realpath**, **seq**, **sleep**, **test**, **true**, **uname**, **which**, **whoami**, **xargs**, **yes**

## Commands that DOS has, too

**find**, **sort**, **date**, **echo**
and some others have a relative in DOS with the same name.
In COMMAND.COM that one starts, in
[bash](bash.md)
the one from Unix.
**busybox find**
always means the one from Unix.

## Names of files

In the output the directories are separated by a slash.
As arguments most commands also take the backslash.

In COMMAND.COM patterns such as
`*.txt`
become the names of the files.
Quotation marks prevent this.
Use
`"`,
since COMMAND.COM does not know
`'`.

## Ends of lines

Commands for texts read lines with &#92;r&#92;n and with &#92;n, and write &#92;r&#92;n as is usual in DOS.
This is also true for
**sed -i**
and
**patch**.
**cat**, **head**, **tail**, **tee**, **tr**, **split**, **dd**
and
**cp**
leave every byte as it is.
**unix2dos**
and
**dos2unix**
convert a file.

## What is different from Linux

There are no symbolic or hard links, and only one user.
**chmod**
only knows whether a file can be written.

Only one program runs at a time, so
**yes**
ends after 1 MB if its output does not go to the screen.

Commands in
**awk**
start with
[bash](bash.md).

# LINKS

A link is a text file with the ending
*.com*
and one line:

	#!link busybox.com

The program after it is started instead, and sees the name of the link.
Without a directory it has to be in that of the link.
You can write links of your own with
[edit](edit.md),
to any program.

# EXAMPLES

The five largest files of a directory:

	ls -lS | head -5

All lines with
`path`
in the files of a directory and everything below it:

	grep -rn path c:/work

Replace a word in a file:

	sed -i "s/red/blue/g" colors.txt

The sum of the second column:

	awk "{ s += $2 } END { print s }" prices.txt

# SEE ALSO

[bash](bash.md),
[find](find.md),
[less](less.md),
[sort](sort.md)

Retro-DOS - January 2, 2027
