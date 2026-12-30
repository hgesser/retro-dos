# ircjr

This is the IRC client IRCjr from mTCP, the TCP/IP programs for DOS by Michael B.
Brutman, adapted for Retro-DOS.

Source: https://github.com/mbbrutman/mTCP, commit f8a92111 of December 2026,
directory `src/APPS/IRCJR` and `src/INCLUDE/IRC.H`. Homepage:
https://www.brutman.com/mTCP/mTCP.html

**License:** GNU General Public License, version 3 or later, see `LICENSE`. It covers
everything in this directory, including the changes.

## Examples

Go to a server and into a channel. After that lines without `/` are sent to the channel:

```
ircjr -nick Anna irc.libera.chat #retro
```

| Input | Meaning |
|---|---|
| `/join #name`, `/part #name` | enter or leave a channel |
| `/query bert` | open a window for a private conversation |
| `/msg bert Hello` | send one private message |
| `/me waves` | tell what you are doing |
| `/nick Berta` | change your name |
| `/quit` | say goodbye and end the program, like Alt-X |

Other commands go to the server as they are, for example `/list` or `/whois bert`. Every
channel and every conversation has its own window: Alt-1 to Alt-9 change to it, Alt-0 is
the window of the server. PgUp and PgDn show older lines, Alt-C closes a window, Alt-L
writes it to a file, Alt-T shows the time of each line, Alt-H shows help. Ctrl-C ends
the program.

**Nothing is encrypted**, so others in the network can read messages and passwords. IRC
with TLS (usually port 6697) does not work, only without (usually port 6667). A command
with a password, such as `/msg NickServ identify ...`, is also visible on the screen, and
in the file if you use Alt-L.

## Configuration

Settings that you always need belong into `a:\dos\etc\ircjr.conf`, one name and its value
per line. Only the nick is necessary, there or as an option.

| Name | Value |
|---|---|
| `IRCJR_NICK` | your name in the chat |
| `IRCJR_USER`, `IRCJR_NAME` | login name and full name that others can see, at first like the nick |
| `IRCJR_PASS` | password of the server, if it wants one |
| `IRCJR_TIMESTAMPS` | `on` shows the time of each line |
| `IRCJR_NICK_UPDATES`, `IRCJR_QUIT_UPDATES` | where to show that others change their name or leave: `none`, `server`, `current` or `all` windows |
| `IRCJR_LOGGING_DEFAULT` | `on` writes all windows to files |
| `IRCJR_LOG_DIR` | directory for these files, with a backslash at the end |
| `IRCJR_BACKSCROLL`, `IRCJR_BACKSCROLL_CHAT`, `IRCJR_BACKSCROLL_SERVER` | lines to keep for channels, conversations and the server, at most 400 |
| `IRCJR_COLOR_SCHEME` | `CGA_MONO` for fewer colors |
| `IRCJR_CONNECT_TIMEOUT`, `IRCJR_REGISTER_TIMEOUT` | how many seconds to wait for the server, at first 30 |

## Changes for Retro-DOS (December 2026)

- TCP/IP comes from the kernel through `libs/mtcp`, the screen is the one of the C library
  with 30 lines. The program also works on the serial port
- The configuration is in `a:\dos\etc\ircjr.conf` instead of the file of mTCP, and it does
  not have to exist. New: the option `-nick`
- Messages are UTF-8 in the network, always. Characters that we do not have become similar
  ones or a question mark
- More lines are kept, log files have long names. Characters that are not allowed in file
  names become `_`
- The processor can rest while nothing happens
- Not here: sounds, statistics of packets, settings for old graphics cards
- Fixed: messages from the server with missing parts crashed the program, too long lines
  stopped it for good, a broken connection while sending did the same. If only a part of a
  message could be sent, it was sent again from the start
