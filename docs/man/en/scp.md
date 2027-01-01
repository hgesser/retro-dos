<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/scp.md)

# NAME

**scp** - copy files from and to another computer, encrypted

# SYNOPSIS

**scp**
\[**-Cpqrv**]
\[**-c**&nbsp;*cipher*]
\[**-i**&nbsp;*key*]
\[**-l**&nbsp;*limit*]
\[**-P**&nbsp;*port*]
*file&nbsp;...*
*target*

# DESCRIPTION

**scp**
copies files over
[ssh](ssh.md).
Either the files or the target are on another computer.
They are written as
*user*@*host*:*file*,
there a
*file*
without
`/`
at the beginning is in the home directory of the user.
If
*target*
is a directory, the files get the same names there.

A single letter in front of the colon is a drive, as in
*d:&#92;file.txt*.
`*`
and
`?`
work on both sides.
Umlauts in names are converted.
Characters that are not possible in names here, for example
`:`,
become
`_`.

# OPTIONS

**-C**

> Accepted, but without compression.

**-c** *cipher*

> Use this cipher, see
> [ssh](ssh.md).

**-i** *key*

> Log in with this private key, see
> [ssh-keygen](ssh-keygen.md).

**-l** *limit*

> Use at most so many kbit/s.

**-P** *port*

> Port of the server, normally 22.
> With a capital letter, unlike
> [ssh](ssh.md).

**-p**

> The copies get the time of the files.

**-q**

> Do not show the progress.

**-r**

> Copy directories with everything in them.

**-v**

> Show what happens.

# ENVIRONMENT

`HOME`
and
`USER`,
see
[ssh](ssh.md).

# EXIT STATUS

0 if everything was copied, otherwise 1.

# EXAMPLES

	scp letter.txt pi@raspberry:

	scp pi@raspberry:/etc/hosts d:\

	scp -r pi@raspberry:pictures d:\pictures

	scp -P 2222 *.txt anna@example.org:texts

# LIMITATIONS

With
**-r**
from another computer the target must not exist yet.
Several files from another computer need a login for each of them, so a key of your own
is practical, or a name with
`*`.
A file that already exists at the target is overwritten without asking, as with
[copy](copy.md).
The other computer needs the program
`scp`,
servers that only know SFTP refuse the connection.

**scp**
comes from Dropbear by Matt Johnston and originally from OpenSSH.

# SEE ALSO

[ssh](ssh.md),
[ssh-keygen](ssh-keygen.md),
[sshd](sshd.md),
[wget](wget.md)

Retro-DOS - December 31, 2026
