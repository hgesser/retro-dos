<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/ctest.md)

# NAME

**ctest** - test the C library

# SYNOPSIS

**ctest**
\[*parameters*]  
**ctest**
**/i**

# DESCRIPTION

**ctest**
is for developers.
It shows its
*parameters*
and the variable
`PATH`
as a program receives them, then it checks functions of the C library: numbers,
texts, memory, files, time and languages.
Then it runs itself a second time on the second core of the processor, and both work
with files and memory at the same time.
In the end it tells the number of checks and errors.

# OPTIONS

**/i**

> Only ask for a name, to test the keyboard.

# EXIT STATUS

0

> All checks passed.

1

> There were errors.

# EXAMPLES

	ctest one "two words"

# SEE ALSO

[hello](hello.md)

Retro-DOS - December 31, 2026
