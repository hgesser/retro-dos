<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/netsurf.md)

# NAME

**netsurf** - graphical web browser

# SYNOPSIS

**netsurf**
\[**-w**&nbsp;*width*&nbsp;**-h**&nbsp;*height*]
\[*file*]

# DESCRIPTION

**netsurf**
shows web pages with CSS, tables and pictures on the large screen.
So far it can only open local files.
Without a
*file*
it shows a start page.
The
*file*
can also be a directory or a single picture.
It knows PNG, JPEG, GIF, WebP, BMP, ICO and simple drawings in SVG.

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

> Stop loading.

Alt-Left, Alt-Right

> Back and forward.

Page up, Page down

> Scroll, as with the wheel of the mouse.

Ctrl-Q

> Quit.

# FILES

*a:&#92;dos&#92;netsurf*

> Files of the browser, such as the start page.

*a:&#92;dos&#92;etc&#92;netsurf&#92;Choices*

> Settings, if you need any.

# EXAMPLES

	netsurf page.htm

	netsurf photo.jpg

	netsurf a:\

# LIMITATIONS

There are no pages from the network and no JavaScript yet.
To download a page, use
[wget](wget.md).

# SEE ALSO

[paint](paint.md),
[wget](wget.md)

Retro-DOS - December 31, 2026
