# Manual pages

`man sort` shows the page about `sort` in Retro-DOS, `man` alone lists all pages. For
reading them on GitHub: [English](../docs/man/en/README.md),
[Deutsch](../docs/man/de/README.md).

| What | Where |
|---|---|
| Sources | `man/en/sort.1`, `man/de/sort.1` |
| Finished pages for `man` | `man/disk`, goes to `\dos\man`, not in git |
| Markdown for GitHub | `docs/man`, generated, do not edit |

`make` builds the finished pages, `make docs` the Markdown. Both use `mandoc`, which
is part of macOS, and `format.pl`. An error in a page stops the build.

## Writing a page

The format is mdoc, that of the BSD manual pages: `man 7 mdoc` on the Mac explains
it. It describes what something is, and the colors follow from that:

| Macro | Meaning | Color |
|---|---|---|
| `.Sh` | heading | yellow |
| `.Nm` | name of the program | white |
| `.Fl q`, `.Cm /w` | option with `-`, any other option | white |
| `.Ar file` | placeholder | cyan |
| `.Pa a:\edos` | file or directory | cyan |
| `.Ql text` | text in quotation marks | |
| `.Dl command` | line with an example | |

- The best start is a copy of a page that exists. The new one needs the same name in
  every language, and `.Nm` in the section NAME must be the name of the file.
- **Write a backslash as `\e`**, so `c:\edos`. The build reports others, because
  `mandoc` would leave them out without a word.
- Begin each sentence on a new line.
- `.Xr sort 1` refers to another page. If that does not exist, the build reports it.
- A command can have several names, such as `md` and `mkdir`: `man/en/md.1` has a line
  `.Nm` for each of them, and `man/en/mkdir.1` contains only the line `.so md.1`.
- `make docs` tells which programs have no page yet.
- The date stays English in all languages: `.Dd December 31, 2026`.
- Only characters of CP437 are possible.
- The order of the sections: NAME, SYNOPSIS, DESCRIPTION, OPTIONS, KEYS, FILES, EXIT
  STATUS, EXAMPLES, LIMITATIONS, SEE ALSO. In German: NAME, ÜBERSICHT, BESCHREIBUNG,
  OPTIONEN, TASTEN, DATEIEN, RÜCKGABEWERT, BEISPIELE, GRENZEN, SIEHE AUCH.
