# httpserv

This is the web server HTTPServ from mTCP, the TCP/IP programs for DOS by Michael B.
Brutman, adapted for Retro-DOS.

Source: https://github.com/mbbrutman/mTCP, commit f8a92111 of December 2026,
directory `src/APPS/HTTPSERV`. Homepage: https://www.brutman.com/mTCP/mTCP.html

**License:** GNU General Public License, version 3 or later, see `LICENSE`. It covers
everything in this directory, including the changes.

## Examples

Show the directory `d:\www` to everybody in the network, with lists of the files:

```
httpserv -doc_root d:\www -dir_indexes
```

The first lines on the screen contain the address for the browser. Alt-H shows help,
Alt-V changes how much is reported, Ctrl-C or pressing Alt-X twice ends the server.
`httpserv -help` shows all options.

As a service it only runs when somebody comes, and other programs can be used meanwhile
(see `man service`):

```
service 80 httpserv -doc_root d:\www -dir_indexes
```

**Everybody who can reach the computer can read all files below the directory.**
Nothing is encrypted, not even passwords. Do not open the server to the internet.

## Configuration

Settings that you always need belong into `a:\dos\etc\httpserv.conf`, one name and its
value per line. The options of the command have priority.

| Name | Value |
|---|---|
| `HTTPSERV_HTTPDOCS` | directory with the files, with its drive |
| `HTTPSERV_PORT` | port, at first 80 |
| `HTTPSERV_DIR_INDEXES` | `yes` shows directories that have no `index.htm` or `index.html` |
| `HTTPSERV_CLIENTS` | connections at the same time, at most and at first 12 |
| `HTTPSERV_LOG_FILE` | file for a log of all requests |
| `HTTPSERV_VERBOSITY` | `low`, `medium` or `high` |
| `HTTPSERV_SERVERNAME` | name to show instead of the address |
| `HTTPSERV_HTTPZIPS` | second directory with the same names, its files packed with `gzip`. Browsers get these if they can unpack them |
| `HTTPSERV_REALMS` | file with passwords, see below |
| `HTTPSERV_DIR_CACHE` | memory for the structure of the directories in KB, 4 to 63 |
| `HTTPSERV_LONG_EXPIRE_HOURS` | how long browsers may keep a file, at first 24 |
| `HTTPSERV_GA_SCRIPT_FILE` | text to insert into the head of the status pages |

A directory can contain a file `htaccess.---`, which nobody can download. The server
reads it once, so start it again after a change:

```
IndexAllowed no
DirectoryIndex start.htm
Map "Another name.txt" real.txt
FileAuth private Family
GeneratedPage status.htm serverstatus
```

- `FileAuth` asks for a password before the file or directory `private` is sent. It
  needs the full name, not the short one with `~`. `Family` is a line in the file of
  `HTTPSERV_REALMS`: this name, the password and the users, for example
  `Family secret anna bert`. Keep that file outside of the directory that all can see
- `GeneratedPage` creates a page: `serverstatus`, `clients`, `cachecmds` (with
  `?add=/file.htm`, `?show=` and `?clear=` keeps files in memory) or `serverquit`,
  which ends the server. Protect the last two with `FileAuth`

## Changes for Retro-DOS (December 2026)

- TCP/IP comes from the kernel through `libs/mtcp`. The status page no longer contains
  statistics of packets or the type of the computer
- The configuration is in `a:\dos\etc\httpserv.conf` instead of the file of mTCP, and
  it does not have to exist
- Long names, also with spaces and umlauts. In addresses and lists they are UTF-8. A
  short name with `~` works like the long one, so it does not get around a password
- 12 connections instead of 8, a larger memory for each of them
- Files are read and sent in larger blocks. Lists of large directories are sent bit by
  bit, so other clients do not have to wait. While nobody is connected the processor
  can rest
- `index.html` as well as `index.htm`, more types of files. Unknown ones are
  `application/octet-stream`
- Times are sent in GMT, for this the time zone in `a:\dos\etc\TZ` is used
- Ctrl-C ends the server
- As a service (`service 80 httpserv ...`) it takes the port of the service, has no
  screen and ends when nobody comes for two seconds. Then the counters of the status page
  start again
- Not here: setting the clock (there is `ntpdate`), messages by UDP and sounds
- The password of a request is not written to the log
- Fixed: empty files kept the client waiting, too long parts of an address could
  overwrite one byte, `gzip;q=0.5` counted as "no gzip", addresses with special
  characters are shown correctly in pages of the server, clients that finish sending
  early still get their answer, requests that are not understood are answered
