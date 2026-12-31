<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/wget.md)

# NAME

**wget** - download a file from a web server

# SYNOPSIS

**wget**
\[**-q**]
\[**-O**&nbsp;*file*]
\[**--no-check-certificate**]
*address*

# DESCRIPTION

**wget**
fetches the file at the
*address*
and saves it in the current directory.
The address begins with
`http://`
or
`https://`,
without either
**wget**
uses http.
A different port follows the name of the server after a colon.

The file gets the last part of the address as its name, or
*index.html*
if there is none.
**wget**
does not overwrite an existing file unless you name it with
**-O**.
If the server names another address,
**wget**
continues there.

With https the data is encrypted, and
**wget**
makes sure that it talks to the right server.
This needs the right date, because certificates are only valid for some time.

# OPTIONS

The options come before the address.

**-q**

> Show nothing except errors.

**-O** *file*

> Save under this name and overwrite an existing file.
> With
> `-`
> the content goes to the output, for example into a pipe.

**--no-check-certificate**

> Accept any server with https.
> The data is encrypted, but nobody knows who is at the other end.

# FILES

*a:&#92;dos&#92;etc&#92;ssl&#92;cert.pem*

> Certificates of the authorities that
> **wget**
> trusts.
> Certificates of your own can be added at the end.

# EXIT STATUS

0

> The file is complete.

1

> The download failed, or the file already exists.

2

> An option is wrong or the address is missing.

# EXAMPLES

Download a file to drive C:

	c:

	wget https://example.org/file.zip

Read a page without saving it:

	wget -O - http://example.org | more

# LIMITATIONS

A file on a drive can have at most 4 GB.
Interrupted downloads start from the beginning.
Passwords and proxy servers are not supported.

# SEE ALSO

[host](host.md),
[netsurf](netsurf.md),
[ntpdate](ntpdate.md),
[ping](ping.md)

Retro-DOS - December 31, 2026
