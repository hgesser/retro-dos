<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/vim.md)

# NAME

**vim**,
**vi** - edit text files

# SYNOPSIS

**vim**
\[**-R**]
\[**-o**&nbsp;|&nbsp;**-O**]
\[**+**\[*line*]]
\[*file&nbsp;...*]  
**vim**
**-**

# DESCRIPTION

**vim**
is the editor Vim, an improved version of
**vi**
from Unix.
**vi**
starts the same program.

**vim**
has modes.
At first every key is a command.
After
**i**
the keys write text, until Esc ends this.
A
**:**
leads to a command at the bottom of the screen.

With
**-**
instead of a file the text comes from the input, for example from a pipe.
**vim**
is always in English.

# OPTIONS

**-R**

> Open the files only for reading.

**-o**, **-O**

> Show every file in a window of its own, below each other or side by side.

**+**&zwnj;*line*

> Start in this line, with
> **+**
> alone in the last one.

**--version**

> Show the version and what it contains.

# KEYS

Esc

> Back to the commands.

i, a, o

> Write before the cursor, after it, or in a new line.

h, j, k, l

> Left, down, up, right.
> The arrow keys work, too.

w, b, 0, $

> Next word, previous word, start and end of the line.

gg, G, 12G

> First line, last line, line 12.

x, dd, dw

> Delete a character, a line, a word.

yy, p

> Copy a line, insert what was copied or deleted.

v, V, Ctrl-V

> Select characters, lines or a block for the next command.

u, Ctrl-R

> Undo, redo.

.

> Repeat the last change.

/text, n

> Search, search again.

Ctrl-W w

> Next window.

# COMMANDS

**:w**, **:w** *file*

> Save.

**:q**, **:q!**

> Quit, or quit without saving.

**:wq**, **:wqa**

> Save and quit, for all files.

**:e** *file*

> Open another file.
> Tab completes names.

**:%s/old/new/g**

> Replace everywhere.

**:split**, **:vsplit**

> Divide the window.

**:!**&zwnj;*command*

> Run a command of COMMAND.COM.

**:r !**&zwnj;*command*

> Insert what it prints.

**:help**, **:help** *subject*

> The detailed help of Vim, for example
> **:help dd**.
> Tab completes subjects.
> Ctrl-] jumps to the subject under the cursor, Ctrl-O back, and
> **:q**
> closes the window.

**:helpgrep** *text*

> Search the whole help,
> **:cn**
> goes to the next match.

**:set number**, **:set ff=unix**

> Show line numbers, or save with line ends as on Unix.

# COLORS

**vim**
colors programs in C, C++ and BASIC, batch files, makefiles and simple files with settings, and indents new
lines in them.
It knows the type of a file by its name.

**:syntax off**, **:syntax on**

> Switch the colors off and on.

**:set ft=basic**

> Choose the type yourself: c, cpp, basic, freebasic, dosbatch, make or conf.

**:filetype indent off**

> No longer indent by language.

# CHARACTER SETS

**vim**
finds out whether a text is in UTF-8, as on the Mac and on Linux, or in the character set 437 of DOS, and saves it in
the same one.
New texts, and those without umlauts and other special characters, get the character set 437.

**:set fenc?**

> Show which one it is: utf-8 or cp437.

**:set fenc=utf-8**, **:set fenc=cp437**

> Convert when saving the next time.
> If
> **vim**
> then reports E513, the text has a character that does not exist in 437.
> The file stays as it was.

**:e ++enc=cp1252**

> Read the text again, here with the character set of Windows.

**set fileencoding=utf-8**

> In
> *\_vimrc*:
> save new texts in UTF-8.

# FILES

*a:&#92;dos&#92;vim*

> Settings for everybody.

*\_vimrc*

> Your own settings, one
> **:set**
> command per line without the colon.
> **vim**
> looks in the main directory of the drives from C: on, or in the directory of the variable
> `HOME`.

*\_viminfo*

> In the same directory
> **vim**
> remembers the last commands, what was copied last and the position in each file.
> **set viminfo=**
> in
> *\_vimrc*
> stops this.

*.name.swp*

> Exists beside a file while it is open.
> If the computer was switched off meanwhile,
> **vim** **-r** *file*
> gets the text back.

# EXAMPLES

	vim c:\autoexec.bat

	vim -O old.txt new.txt

	dir | vim -

# LIMITATIONS

Colors for other languages are missing.
The help of Vim also describes some things that do not exist here, see
**:help retrodos**.
The screen only shows characters of DOS.
For others, for example the euro sign, there is a similar one or a question mark, but the text keeps them.
There is no mouse.

# SEE ALSO

[edit](edit.md),
[less](less.md)

Retro-DOS - January 2, 2027
