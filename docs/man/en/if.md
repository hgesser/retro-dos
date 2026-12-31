<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/if.md)

# NAME

**if** - run a command only under a condition

# SYNOPSIS

**if**
\[**not**]
**errorlevel**&nbsp;*number*&nbsp;*command*  
**if**
\[**not**]
**exist**&nbsp;*file*&nbsp;*command*  
**if**
\[**not**]
*text1*==*text2*&nbsp;*command*

# DESCRIPTION

**if**
is a command of COMMAND.COM.
It runs the
*command*
if the condition is true, or with
**not**
if it is false.

**errorlevel** *number*

> The last program returned this
> *number*
> or a larger one.
> So ask for the largest number first.
> The pages of the programs tell what their numbers mean.

**exist** *file*

> The
> *file*
> exists.
> The name can contain
> `*`
> and
> `?`.

*text1*==*text2*

> Both texts are the same.
> Upper and lower case matter here.
> Put them in quotation marks if one of them can be empty or contain spaces.

# EXAMPLES

	if exist c:\games\*.bas echo There are games.

	if "%1"=="" goto help

	find "error" log.txt > result.txt

	if not errorlevel 1 echo There were errors.

# LIMITATIONS

`%1`
keeps the quotation marks of a parameter.
So
`"%1"==""`
is a syntax error if the parameter was typed with quotation marks and contains
spaces.

# SEE ALSO

[command](command.md),
[goto](goto.md)

Retro-DOS - December 31, 2026
