<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/host.md)

# NAME

**host** - show the IP addresses of a name

# SYNOPSIS

**host**
*name*
\[*server*]

# DESCRIPTION

**host**
looks up which IP addresses belong to the
*name*,
for example of a web server.
First it looks in the file
*hosts*,
then it asks the DNS server from
*resolv.conf*,
or if there is none, the one from the router.
With a
*server*
it asks that one.

# FILES

*a:&#92;dos&#92;etc&#92;hosts*

> Names and addresses of your own.

*a:&#92;dos&#92;etc&#92;resolv.conf*

> DNS servers, and endings for names without a dot.

# EXIT STATUS

0

> The
> *name*
> has at least one address.

1

> Nothing found, or there is no network.

2

> The number of parameters is wrong.

# EXAMPLES

	host example.org

	host example.org 9.9.9.9

# SEE ALSO

[ipconfig](ipconfig.md),
[ping](ping.md)

Retro-DOS - December 31, 2026
