<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/ssh.md)

# NAME

**ssh** - work on another computer over an encrypted connection

# SYNOPSIS

**ssh**
\[**-qTty**]
\[**-c**&nbsp;*ciphers*]
\[**-i**&nbsp;*key*]
\[**-K**&nbsp;*seconds*]
\[**-l**&nbsp;*user*]
\[**-p**&nbsp;*port*]
\[*user*@]*host*
\[*command*]

# DESCRIPTION

**ssh**
logs in on another computer, for example one with Linux or macOS, and shows its
command line.
Everything is encrypted, also the password.
*host*
is a name or an IP address.

What the other computer prints has a black background.
Programs with a full screen, such as
`vim`
or
`htop`,
work as well.
The connection ends with the command
`exit`.

With a
*command*,
**ssh**
only runs this and shows its output.

## The key of the server

Every server has a key.
**ssh**
shows its fingerprint at the first connection and asks whether it is right.
On the server
`ssh-keygen -lf`
with the file of its public key, for example
*/etc/ssh/ssh\_host\_ed25519\_key.pub*,
shows the same fingerprint.
After
`y`
**ssh**
remembers the key.
If the server has another one later,
**ssh**
refuses the connection: either the server was installed again, or somebody in between
pretends to be the server.
In the first case
`ssh-keygen -R`
with the name of the server forgets the old key.

## Login without a password

[ssh-keygen](ssh-keygen.md)
creates a key of your own.
If the server knows its public part,
**ssh**
does not ask for a password.

## Keys during the connection

All keys go to the other computer, also Ctrl-C.
At the beginning of a line these have a meaning for
**ssh**
itself:

**~.**

> End the connection, also when the other computer does not answer any more.

**~~**

> Send one
> `~`.

# OPTIONS

**-c** *ciphers*

> Use one of these ciphers, separated by commas.
> `-c help`
> lists them.

**-i** *key*

> Log in with the private key in this file.

**-K** *seconds*

> Send something after so many seconds of silence, so that a router does not forget the
> connection.

**-l** *user*

> The user name, instead of
> *user*@.

**-p** *port*

> Port of the server, normally 22.

**-q**

> Do not show the greeting of the server before the login.

**-T**

> Run without a terminal.

**-t**

> Use a terminal for a
> *command*,
> too.
> Programs with a full screen need this.

**-y**

> Accept the key of an unknown server without asking.

**ssh**
without parameters shows all options.

# ENVIRONMENT

`HOME`

> If it is set, the files are in the directory
> *.ssh*
> there, as on Linux.

`TERM`

> Name of the terminal for the other computer, normally
> `linux`.

`USER`

> User name if there is none in the call.

# FILES

*a:&#92;dos&#92;etc&#92;ssh&#92;known\_hosts*

> Keys of the servers that
> **ssh**
> knows.
> Messages call it
> *~/.ssh/known\_hosts*.

*a:&#92;dos&#92;etc&#92;ssh&#92;id\_ed25519*

> Your private key.
> **ssh**
> also uses
> *id\_ecdsa*
> or
> *id\_rsa*
> if it does not exist.

# EXIT STATUS

The one of the
*command*
on the other computer, or 1 if the connection failed.

# EXAMPLES

	ssh pi@192.168.1.10

	ssh -p 2222 anna@example.org

	ssh -t pi@raspberry htop

	ssh pi@raspberry uname -a

Drive A: forgets changes when the power goes off.
To keep the keys on another drive, for example in
*autoexec.bat*:

	set HOME=d:\

# LIMITATIONS

Private keys that have a password themselves do not work.
Forwarding of ports and work in the background
(**-f**)
are not possible.
Characters that are not in the character set of the PC appear as similar ones or as
`?`.
Without random numbers from the hardware, for example in QEMU,
**ssh**
refuses to work, because the encryption would not be secure.

**ssh**
is the client of Dropbear by Matt Johnston.

# SEE ALSO

[host](host.md),
[netcat](netcat.md),
[ping](ping.md),
[scp](scp.md),
[ssh-keygen](ssh-keygen.md),
[sshd](sshd.md)

Retro-DOS - December 31, 2026
