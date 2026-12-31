<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/ssh-keygen.md)

# NAME

**ssh-keygen** - create a key to log in without a password

# SYNOPSIS

**ssh-keygen**
\[**-t**&nbsp;*type*]
\[**-b**&nbsp;*bits*]
\[**-C**&nbsp;*comment*]
\[**-f**&nbsp;*file*]  
**ssh-keygen**
**-l**&nbsp;|&nbsp;**-y**
\[**-f**&nbsp;*file*]  
**ssh-keygen**
**-R**&nbsp;*host*

# DESCRIPTION

**ssh-keygen**
creates a key of your own for
[ssh](ssh.md)
and
[scp](scp.md).
It has two parts in two files:
*id\_ed25519*
is private and stays here,
*id\_ed25519.pub*
is public and goes to the servers.
A server that knows the public key lets you in without a password.

Everybody who has the private file can log in with it, for example when a USB stick gets
lost.
Then delete the line of the key from
*.ssh/authorized\_keys*
on the servers.

# OPTIONS

**-b** *bits*

> Size of the key, for
> `rsa`
> 1024 to 4096, normally 3072, for
> `ecdsa`
> 256, 384 or 521.

**-C** *comment*

> Text at the end of the public key that says whose key it is.

**-f** *file*

> Use this file.

**-l**

> Show the fingerprint of a key, also of a public one.

**-R** *host*

> Forget the key of a server, for example because it was installed again.

**-t** *type*

> Type of the key:
> `ed25519`
> is the usual one,
> `ecdsa`
> and
> `rsa`
> are for old servers.

**-y**

> Show the public key that belongs to a private one.

# ENVIRONMENT

`HOME`,
see
[ssh](ssh.md).

# FILES

*a:&#92;dos&#92;etc&#92;ssh&#92;id\_ed25519*

> The private key, or in the directory
> *.ssh*
> in
> `HOME`.
> The names of the others are
> *id\_ecdsa*
> and
> *id\_rsa*.

# EXIT STATUS

0, or 1 after an error, or 2 if the options are wrong.

# EXAMPLES

Create a key on drive D:, so that it is still there after the power was off, and take it
to a server.
This asks for the password a last time:

	set HOME=d:\

	ssh-keygen

	type d:\.ssh\id_ed25519.pub | ssh pi@raspberry "mkdir -p .ssh; cat >> .ssh/authorized_keys"

	ssh pi@raspberry

The files are the same as those of OpenSSH on Linux and macOS.

# LIMITATIONS

The private key cannot have a password.
Keys with one from another computer do not work here.

# SEE ALSO

[scp](scp.md),
[ssh](ssh.md),
[sshd](sshd.md)

Retro-DOS - December 31, 2026
