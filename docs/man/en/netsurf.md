<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/netsurf.md)

# NAME

**netsurf** - graphical web browser

# SYNOPSIS

**netsurf**
\[**-w**&nbsp;*width*&nbsp;**-h**&nbsp;*height*]
\[*address*&nbsp;|&nbsp;*file*]  
**netsurf**
`?`
*words*

# DESCRIPTION

**netsurf**
shows web pages with CSS, tables and pictures on the large screen.
It loads them with HTTP and HTTPS, and knows links, forms, logins and cookies.
Without an argument it shows a start page.

An
*address*
without
`http://`
or
`https://`
gets
`https://`,
but IP addresses, names without a dot and those with a port get
`http://`.
If the certificate of a server is not valid,
**netsurf**
shows a warning and asks whether to proceed.

The
*file*
can also be a directory or a single picture.
It knows PNG, JPEG, GIF, WebP, BMP, ICO and simple drawings in SVG.

With a question mark
**netsurf**
searches the web for the
*words*.
In the address bar it is only necessary for words that look like an address.
A single word goes to a server if the file
*hosts*
knows it, or with a slash behind it:
`nas/`.

# OPTIONS

**-w** *width* **-h** *height*

> Size of the screen in pixels.
> Without it
> **netsurf**
> uses the largest one possible.

# KEYS

Ctrl-L

> Go to the address bar.
> Paths like
> *a:&#92;page.htm*
> work there, too.

F5

> Reload the page.

Esc

> Stop loading, or cancel the downloads.

Alt-Left, Alt-Right

> Back and forward.

Page up, Page down

> Scroll, as with the wheel of the mouse.

F3, F4

> Make the page smaller or larger.

F2

> Back to the normal size.

Ctrl-D

> Add the page to the bookmarks, or remove it.

Ctrl-B

> Show the bookmarks.

Ctrl-S

> Save the page or picture.

Ctrl-Q

> Quit.

# DOWNLOADS

**netsurf**
saves files that it cannot show, such as archives.
An existing file is never overwritten, the new one gets a number then.
The line at the bottom shows the progress.

# ENVIRONMENT

`DOWNLOADS`

> Directory for downloads.
> Without it they go to the current one.

`BOOKMARKS`

> File with the bookmarks.
> Drive A: forgets changes when the power goes off, so a file on another drive is better.

# FILES

*a:&#92;dos&#92;netsurf*

> Files of the browser, such as the start page.

*a:&#92;dos&#92;etc&#92;ssl&#92;cert.pem*

> Certificates of the authorities that
> **netsurf**
> trusts.

*a:&#92;dos&#92;etc&#92;netsurf.conf*

> The search engine: the word
> `search`
> and an address in which
> `%s`
> stands for the words.
> At first it is DuckDuckGo.

*a:&#92;dos&#92;etc&#92;netsurf&#92;bookmarks.htm*

> The bookmarks, a page with a link in every line.

*a:&#92;dos&#92;netsurf&#92;fonts*

> The fonts.

*a:&#92;dos&#92;etc&#92;netsurf&#92;Choices*

> Settings, if you need any.

# EXAMPLES

	netsurf example.com

	netsurf? ms-dos commands

	netsurf http://192.168.1.10:8080/

	netsurf page.htm

	netsurf photo.jpg

	netsurf a:\

	set BOOKMARKS=d:\bookmarks.htm

# LIMITATIONS

There is no JavaScript, so some pages stay empty or incomplete.
Cookies and logins are forgotten when you quit.
Pages cannot bring their own fonts.

HTTPS needs the random numbers of the Raspberry Pi, so it does not work in QEMU.
To check certificates the date has to be right, see
[ntpdate](ntpdate.md).

# SEE ALSO

[ntpdate](ntpdate.md),
[paint](paint.md),
[wget](wget.md)

Retro-DOS - December 31, 2026
