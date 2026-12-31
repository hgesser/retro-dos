// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// download.h: what main.c needs from download.c and bookmarks.c

#pragma once

struct browser_window;
struct gui_download_table;

extern struct gui_download_table *download_table;

// Show a message in CP437 at the bottom of the window for some seconds
void show_message(const char *text);

// Cancel all of them and delete the files, returns 0 if there are none
int  download_stop(void);
// The same after NetSurf has ended
void download_quit(void);
// Save the page or picture in this window
void download_page(struct browser_window *bw);

// Add the page in this window to the bookmarks, or take it away
void bookmark_toggle(struct browser_window *bw);
void bookmark_show(struct browser_window *bw);
