<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/httpserv.md)

# NAME

**httpserv** - web server for the files of a directory

# SYNOPSIS

**httpserv**
\[*options*]

# DESCRIPTION

**httpserv**
shows a directory to all browsers in the network.
The first lines on the screen contain the address for the browser.
**httpserv**
comes from mTCP by Michael B. Brutman.

Everybody who can reach this computer can read all files in the directory and
below it.
Nothing is encrypted, not even passwords.
So do not open
**httpserv**
to the internet.

# AS A SERVICE

With
[service](service.md)
the server only runs when somebody comes, and you can go on working meanwhile:

	service 80 httpserv -doc_root d:\www

It always takes the port of the service, and it ends two seconds after the last visit.
[dmesg](dmesg.md)
only shows its errors.
For all requests, set
`HTTPSERV_LOG_FILE`
in the settings, or
`HTTPSERV_VERBOSITY medium`.

# OPTIONS

**-doc\_root** *directory*

> The
> *directory*
> with the files, with its drive.

**-dir\_indexes**

> Show lists of the files.
> Without it only directories with
> *index.htm*
> or
> *index.html*
> can be opened.

**-port** *number*

> Port, 80 if not given.

**-clients** *number*

> Connections at the same time, at most 12.

**-shutdown\_at** *time*

> End at this
> *time*,
> for example
> `18:30`.

**-help**

> Show the options.

# KEYS

Alt-H

> Help.

Alt-V

> How much is shown.

Alt-L

> Switch the log file on or off.

Alt-X twice, Ctrl-C

> Quit.

# FILES

*a:&#92;dos&#92;etc&#92;httpserv.conf*

> Settings that you always need.
> The options have priority.

# EXAMPLES

	httpserv -doc_root d:\www -dir_indexes

# SEE ALSO

[ipconfig](ipconfig.md),
[service](service.md),
[wget](wget.md)

Retro-DOS - December 31, 2026
