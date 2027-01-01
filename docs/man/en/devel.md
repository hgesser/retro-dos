<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/devel.md)

# NAME

**devel** - prepare a drive for your own programs

# SYNOPSIS

**devel**
*drive*

# DESCRIPTION

Drive A: forgets changes, so your own programs belong on another
*drive*.
**devel**
creates these directories there, if they do not exist:

*d:&#92;local&#92;src*

> Source code.

*d:&#92;local&#92;bin*

> Finished programs.
> They start from every directory.

*d:&#92;local&#92;include*

> Headers of your own libraries.

*d:&#92;local&#92;lib*

> The libraries themselves.

It also sets the variables that
[tcc](tcc.md)
needs.
They are gone after switching off, so the best place for the command is your
*autoexec.bat*.
**devel**
is a batch file, so another one needs
`call`
to start it.

# ENVIRONMENT

`CPATH`

> Directory with your headers.

`LIBRARY_PATH`

> Directory with your libraries.

`PATH`

> Gets the directory with your programs as the last one.

`HOME`

> The
> *drive*,
> unless it is already set.

# FILES

*a:&#92;dos&#92;devel*

> The compiler and everything that belongs to it.

*a:&#92;dos&#92;devel&#92;examples*

> Examples.
> Copy them before you change or compile them.

# EXAMPLES

	devel d:

	cd d:\local\src

	copy a:\dos\devel\examples\*.*

In
*autoexec.bat*:

	call devel d:

# SEE ALSO

[call](call.md),
[edit](edit.md),
[make](make.md),
[path](path.md),
[set](set.md),
[tcc](tcc.md)

Retro-DOS - January 1, 2027
