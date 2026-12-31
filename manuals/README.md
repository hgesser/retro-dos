# Manuals

Books about Retro-DOS as PDF, in German and English, all with the same layout:

| Manual | Directory | State |
|---|---|---|
| User Manual / Benutzerhandbuch | `user` | first version |
| Technical Manual / Technisches Handbuch | `technical` | planned |
| Developer Manual / Entwicklerhandbuch | `developer` | planned |

`make -C manuals` builds everything, `make -C manuals de` or `en` only one language. The
PDF files are in `manuals/build`, which is not in git. This needs LuaLaTeX with `latexmk`
(MacTeX or TeX Live), `mandoc` and Perl.

## Structure

| File | Purpose |
|---|---|
| `common/retrodos.cls` | the layout and all commands for the text, for every manual |
| `common/lang-de.tex`, `lang-en.tex` | fixed texts such as "Hinweis" and "Note", imprint |
| `common/man2tex.pl` | turns pages from `../man` into LaTeX |
| `user/de`, `user/en` | the text. Both languages have the same files |
| `user/de/programs` | one chapter for each program |
| `user/images` | pictures, with the language at the end of the name if it matters |

The part "Quick reference" of a chapter and the commands in the appendix come from the
[manual pages](../man/README.md). So change options, keys and files there, not here. The
chapters themselves explain and show examples.

## Writing

| LaTeX | Meaning |
|---|---|
| `\cmd{dir a:\dos}` | a command. A backslash stands for itself |
| `\file{a:\autoexec.bat}` | a file or directory, likewise |
| `\code{a:\bs dos}` | the same for headings, captions and other arguments, with `\bs` |
| `\key{Ctrl}+\key{C}` | keys |
| `\menu{File}` | a menu or button |
| `\prog{less}` | name of a program or command with a link to its chapter |
| `\begin{screen}` | text on the screen. What the user types is `¦i‹dir›` |
| `\begin{note}`, `{tip}`, `{warning}` | hints |
| `\screenshot[width]{file}{caption}` | a picture |
| `\toolchapter{less}{reading texts}` | starts the chapter of a program |
| `\reference{less}` | its quick reference, at the end |

A new program needs its manual pages, a file in `programs` for each language and a line in
both files `manual.tex`. Examples should be real output, German ones after `set LANG=de`.
