// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// download.c: saves files that NetSurf cannot show, in the directory from the variable
// DOWNLOADS or else in the current one. An existing file stays as it is, the new one gets
// a number then. The line at the bottom of the window shows what happens

#include <libintl.h>
#include <limits.h>
#include <netname.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include <libnsfb.h>
#include <libnsfb_event.h>

#include "utils/errors.h"
#include "utils/nsurl.h"
#include "netsurf/browser_window.h"
#include "netsurf/download.h"
#include "desktop/download.h"
#include "framebuffer/gui.h"
#include "framebuffer/fbtk.h"
#include "framebuffer/schedule.h"

#include "download.h"
#include "unix.h"

#define NAME_LENGTH   100
#define MESSAGE_TIME  6000              // milliseconds that a message stays
#define PROGRESS_TIME 250000

struct gui_download_window {
    struct gui_download_window *next;
    struct download_context    *context;
    FILE    *file;
    char     path[PATH_MAX];
    uint64_t size, bytes;               // size = 0: unknown
    uint64_t shown;                     // time of the last message
};

static struct gui_download_window *downloads;

// ---- Messages ----

static bool  message_visible;
static char *text_behind;               // what NetSurf wanted to show meanwhile

static void end_message(void *unused)
{
    (void)unused;
    message_visible = false;
    // Without another text it stays
    if (window_list && text_behind) fbtk_set_text(window_list->status, text_behind);
    free(text_behind);
    text_behind = 0;
}

void show_message(const char *text)
{
    if (!window_list) return;
    fbtk_set_text(window_list->status, unix_message(text));
    message_visible = true;
    framebuffer_schedule(MESSAGE_TIME, end_message, 0); // takes the place of the last one
}

// gui.c calls this one instead of fbtk_set_text, see build.mk. Otherwise the smallest
// movement of the mouse would replace our message
void netsurf_set_text(fbtk_widget_t *widget, const char *text)
{
    if (message_visible && window_list && widget == window_list->status) {
        free(text_behind);
        text_behind = strdup(text);
    } else {
        fbtk_set_text(widget, text);
    }
}

static void show_progress(struct gui_download_window *d)
{
    char text[PATH_MAX + 100];
    unsigned long long done = d->bytes / 1024, all = (d->size + 1023) / 1024;
    if (d->size) snprintf(text, sizeof text, _("%s: %llu of %llu KB"), d->path, done, all);
    else         snprintf(text, sizeof text, _("%s: %llu KB"), d->path, done);
    show_message(text);
    d->shown = net_micros();
}

// ---- Names ----

static int hex(char c)
{
    const char *digits = "0123456789abcdef";
    const char *p = c ? strchr(digits, c | 0x20) : 0;
    return p ? p - digits : -1;
}

// The server chooses the name, so it must neither lead to another directory nor to a
// device
static void clean_name(char *name, const char *from, const char *type)
{
    static const char *const devices[] = {
        "con", "nul", "prn", "aux", "clock$", "com1", "com2", "com3", "com4",
        "lpt1", "lpt2", "lpt3",
    };
    size_t n = 0;
    while (*from == '.' || *from == ' ') from++;
    for (const char *s = from; *s && n < NAME_LENGTH - 5; s++) {
        int c = (unsigned char)*s;
        if (c == '%' && hex(s[1]) >= 0 && hex(s[2]) >= 0) {
            c = hex(s[1]) << 4 | hex(s[2]);
            s += 2;
        }
        if (c >= 0x80 && c < 0xC0) continue;            // the rest of a UTF-8 character
        name[n++] = c < ' ' || c > 0x7E || strchr("\\/:*?\"<>|", c) ? '_' : c;
    }
    while (n > 0 && (name[n - 1] == '.' || name[n - 1] == ' ')) n--;
    name[n] = 0;
    if (!n) n = strlen(strcpy(name, "download"));
    if (!strchr(name, '.') && type && strcasecmp(type, "text/html") == 0) strcat(name, ".htm");
    size_t base = strcspn(name, ".");
    for (size_t i = 0; i < sizeof devices / sizeof *devices; i++)
        if (strlen(devices[i]) == base && strncasecmp(name, devices[i], base) == 0)
            name[0] = '_';
}

// Find a name that is still free
static bool choose_path(char *path, const char *name)
{
    const char *dir = getenv("DOWNLOADS"), *end = strrchr(name, '.');
    int base = end && end > name ? (int)(end - name) : (int)strlen(name);
    size_t n = dir ? strlen(dir) : 0;
    const char *slash = n && !strchr("\\/:", dir[n - 1]) ? "\\" : "";
    struct stat s;
    for (int i = 0; i < 1000; i++) {
        char number[12] = "";
        if (i) snprintf(number, sizeof number, "-%d", i);
        if (snprintf(path, PATH_MAX, "%s%s%.*s%s%s", dir ? dir : "", slash, base, name, number,
                     name + base) >= PATH_MAX)
            return false;
        if (stat(path, &s) != 0) return true;
    }
    return false;
}

// ---- Table for NetSurf ----

static void forget(struct gui_download_window *d)
{
    struct gui_download_window **p = &downloads;
    while (*p && *p != d) p = &(*p)->next;
    if (*p) *p = d->next;
    free(d);
}

// Not every caller can do without the context right now, so do it a bit later
static void destroy_context(void *context)
{
    download_context_destroy(context);
}

static void fail(struct gui_download_window *d, const char *why)
{
    char text[PATH_MAX + 200];
    if (d->file) fclose(d->file);
    unlink(d->path);
    snprintf(text, sizeof text, _("%s not saved: %s"), d->path, why);
    show_message(text);
    framebuffer_schedule(0, destroy_context, d->context);
    forget(d);
}

static struct gui_download_window *create(struct download_context *context,
                                          struct gui_window *parent)
{
    (void)parent;                       // there is only one
    char name[NAME_LENGTH];
    struct gui_download_window *d = calloc(1, sizeof *d);
    if (!d) return 0;
    clean_name(name, download_context_get_filename(context),
               download_context_get_mime_type(context));
    if (!choose_path(d->path, name) || !(d->file = fopen(d->path, "wb"))) {
        char text[PATH_MAX + 100];
        snprintf(text, sizeof text, _("cannot create %s"), d->path);
        show_message(text);
        free(d);
        return 0;
    }
    d->context = context;
    d->size = download_context_get_total_length(context);
    d->next = downloads;
    downloads = d;
    show_progress(d);
    return d;
}

static nserror data(struct gui_download_window *d, const char *bytes, unsigned size)
{
    if (fwrite(bytes, 1, size, d->file) != size) {
        fail(d, _("the disk is full"));
        return NSERROR_SAVE_FAILED;
    }
    d->bytes += size;
    if (d->bytes > d->size) d->size = 0;    // it was the size of the compressed file
    if (net_micros() - d->shown > PROGRESS_TIME) show_progress(d);
    return NSERROR_OK;
}

static void error(struct gui_download_window *d, const char *message)
{
    // This text is in UTF-8 already, so our own is safer
    (void)message;
    fail(d, _("the connection was interrupted"));
}

static void done(struct gui_download_window *d)
{
    char text[PATH_MAX + 100];
    int bad = fclose(d->file);
    d->file = 0;
    if (bad) {
        fail(d, _("the disk is full"));
        return;
    }
    snprintf(text, sizeof text, _("%s saved, %llu bytes"), d->path,
             (unsigned long long)d->bytes);
    show_message(text);
    framebuffer_schedule(0, destroy_context, d->context);
    forget(d);
}

static struct gui_download_table table = {
    .create = create, .data = data, .error = error, .done = done,
};

struct gui_download_table *download_table = &table;

// ---- For main.c ----

int download_stop(void)
{
    if (!downloads) return 0;
    while (downloads) {
        download_context_abort(downloads->context);
        fail(downloads, _("canceled"));
    }
    return 1;
}

void download_quit(void)
{
    for (struct gui_download_window *d = downloads; d; d = d->next) {
        fclose(d->file);
        unlink(d->path);
        printf(_("%s not saved: %s"), d->path, _("canceled"));
        printf("\n");
    }
}

void download_page(struct browser_window *bw)
{
    nserror error = browser_window_navigate(bw, browser_window_access_url(bw), 0,
                                            BW_NAVIGATE_DOWNLOAD, 0, 0, 0);
    if (error != NSERROR_OK) show_message(_("This page cannot be saved"));
}
