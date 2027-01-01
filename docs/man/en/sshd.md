<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/sshd.md)

# NAME

**sshd** - work here and copy files from another computer

# SYNOPSIS

**service 22 sshd**  
**sshd**

# DESCRIPTION

With
**sshd**
you can use Retro-DOS from another computer, with the usual
`ssh`
of Linux, macOS or Windows.
The connection is encrypted.
Everybody sees the same: what is on the screen of the Pi appears in the window, too, and
keys work on both sides.
The program in front goes on when the connection ends.

**sshd**
is a service, see
[service](service.md).
Without
**service**
it prepares everything:
it creates the key of this computer if there is none yet, shows the fingerprint, and
tells which file needs the keys of the visitors.

## Log in

Only keys are accepted, no passwords.
The public key of each visitor belongs in its own line of the file
*authorized\_keys*.
The user name does not matter.

Everybody who logs in can do whatever you can do at the keyboard.
So only add keys that you trust, and do not open the port to the internet without need.

At the first connection the other computer shows a fingerprint.
It has to be the same as the one that
**sshd**
shows here.

## Leave

Press Enter, then
`~`
and
`.`,
or close the window.
`service 22 off`
ends the server and also the connection.

## Copy files

`scp`
and
`sftp`
of the other computer copy files in both directions, and so do programs with windows that
know SFTP, for example FileZilla.
A path begins with the drive:
*d:/texts/letter.txt*.
Without a drive it starts in
`HOME`.
In
`sftp`,
`cd d:/`
changes the drive, in all other places
*/d:/*
is right there, and
*/*
shows all drives.

Umlauts in names are converted.
Characters that are not possible here become
`_`.
Existing files are overwritten without asking.

## Window

The screen has 80 columns and 30 lines.
In a smaller window you see the part around the cursor.
Graphics, for example of
[netsurf](netsurf.md),
are only visible on the screen of the Pi.
If the connection is slow, some steps in between are left out.

# ENVIRONMENT

`HOME`

> The files are in the directory
> *.ssh*
> there, otherwise in
> *a:&#92;dos&#92;etc&#92;ssh*.
> Drive A: forgets them when the power goes off.
> So set
> `HOME`
> to another drive before you call
> **service**.

# FILES

*d:&#92;.ssh&#92;authorized\_keys*

> Public keys that may log in, in the format of OpenSSH.
> With
> `no-pty`
> in front of a key it can only copy files.
> With
> `command=`
> it cannot do anything.

*d:&#92;.ssh&#92;ssh\_host\_ed25519\_key*

> The private key of this computer.
> Never give it to anybody.
> If it is deleted,
> **sshd**
> creates another one, and the other computers warn that the key has changed.

# EXIT STATUS

0, after an error 1, with wrong options 2.

# EXAMPLES

Prepare everything on drive D:, and fetch the public key of a Mac where
"Remote Login"
is turned on:

	set HOME=d:\

	sshd

	scp anna@192.168.1.5:.ssh/id_ed25519.pub d:\.ssh\authorized_keys

	service 22 sshd

Then on the Mac, with the address that
[ipconfig](ipconfig.md)
shows:

	ssh pi@192.168.1.20

Copy a file there, and a directory back:

	scp letter.txt pi@192.168.1.20:d:/texts/

	scp -r pi@192.168.1.20:d:/texts .

To have the server always, write the lines with
`set`
and
`service`
into
*autoexec.bat*.

# LIMITATIONS

There can be one connection at a time.
Meanwhile the programs of other services have to wait, for example a web server.

So
`scp`
cannot connect while a session is open, unless both use the same connection.
OpenSSH on Linux and macOS does that with these lines in its file
*~/.ssh/config*:

	Host retro

	 HostName 192.168.1.20

	 User pi

	 ControlMaster auto

	 ControlPath ~/.ssh/%C

Then
`ssh retro`
and
`scp letter.txt retro:d:/`
work at the same time.

If the other computer disappears without a farewell, this is noticed after 45 seconds.

Single commands such as
`ssh pi@192.168.1.20 dir`
and passing on ports are not possible.
Files that a program here is using cannot be overwritten.
Directories do not keep their time, and permissions are ignored.

The random numbers for the encryption come from the hardware.
So
**sshd**
does not work in QEMU.

# SEE ALSO

[dmesg](dmesg.md),
[ipconfig](ipconfig.md),
[scp](scp.md),
[service](service.md),
[ssh](ssh.md),
[ssh-keygen](ssh-keygen.md)

# AUTHORS

The server comes from Dropbear by
Matt Johnston.

Retro-DOS - December 31, 2026
