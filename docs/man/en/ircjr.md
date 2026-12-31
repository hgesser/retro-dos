<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/ircjr.md)

# NAME

**ircjr** - chat over IRC

# SYNOPSIS

**ircjr**
\[**-nick**&nbsp;*name*]
\[**-port**&nbsp;*number*]
*server*
\[#*channel*]

# DESCRIPTION

**ircjr**
connects to an IRC
*server*,
where many people chat in channels.
Lines without
`/`
at the beginning go to the channel of the current window.
**ircjr**
comes from mTCP by Michael B. Brutman.

These commands are used most often, others go to the server as they are:

`/join #name`

> Enter a channel.

`/part #name`

> Leave a channel.

`/query name`

> Open a window for a private conversation.

`/msg name text`

> Send one private message.

`/me text`

> Tell what you are doing.

`/nick name`

> Change your name.

`/quit`

> Quit.

# OPTIONS

**-nick** *name*

> Your name in the chat.

**-port** *number*

> Port of the
> *server*,
> 6667 if not given.

**-help**

> Show the options.

# KEYS

Alt-1 to Alt-9

> Go to a window.

Alt-0

> Go to the window of the server.

Page up, Page down

> Older and newer lines.

Alt-C

> Close the window.

Alt-L

> Write the window to a file.

Alt-T

> Show the time of each line.

Alt-H

> Help.

Alt-X, Ctrl-C

> Quit.

# FILES

*a:&#92;dos&#92;etc&#92;ircjr.conf*

> Settings that you always need, such as your name.

# EXAMPLES

	ircjr -nick Anna irc.libera.chat #retro

# LIMITATIONS

Nothing is encrypted, so others in the network can read messages and passwords.
Servers that only allow TLS do not work.

# SEE ALSO

[netcat](netcat.md)

Retro-DOS - December 31, 2026
