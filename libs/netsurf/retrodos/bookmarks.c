// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bookmarks.c: the bookmarks of the browser are a page with links, one in every line. It
// is \dos\etc\netsurf\bookmarks.htm, or the file from the variable BOOKMARKS. The user may
// change it with an editor, so everything else in it stays as it is

#include <libintl.h>
#include <limits.h>
#include <netname.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "utils/errors.h"
#include "utils/nsurl.h"
#include "netsurf/browser_window.h"

#include "download.h"
#include "unix.h"

#define BOOKMARK_DIR NET_CONFIG "netsurf"
#define MAX_FILE  (4 << 20)

// The title comes twice
static const char empty_page[] =
    "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n<title>%s</title>\n"
    "<style>\n"
    "body { font-family: sans-serif; margin: 24px; background: #ffffff; color: #202020 }\n"
    "h1   { color: #0000a8; border-bottom: 2px solid #a8a8a8 }\n"
    "li   { margin: 6px 0 }\n"
    "</style>\n</head>\n<body>\n<h1>%s</h1>\n<ul>\n</ul>\n</body>\n</html>\n";

static const char *file_name(void)
{
    const char *name = getenv("BOOKMARKS");
    return name && *name ? name : BOOKMARK_DIR "\\bookmarks.htm";
}

static char *new_page(void)
{
    size_t size = sizeof empty_page + 100;
    char *text = malloc(size);
    const char *title = _("Bookmarks");
    if (text) snprintf(text, size, empty_page, title, title);
    return text;
}

// The whole file, or an empty page if there is none. 0 = it cannot be read
static char *read_file(void)
{
    struct stat s;
    if (stat(file_name(), &s) != 0) return new_page();
    FILE *f = s.st_size < MAX_FILE ? fopen(file_name(), "rb") : 0;
    if (!f) return 0;
    char *text = malloc(s.st_size + 1);
    size_t n = text ? fread(text, 1, s.st_size, f) : 0;
    fclose(f);
    if (text && n != (size_t)s.st_size) {
        free(text);
        return 0;
    }
    if (text) text[n] = 0;
    return text;
}

// First under another name, so that a full disk does not cost the old bookmarks
static bool write_file(const char *a, size_t a_size, const char *b, const char *c)
{
    char other[PATH_MAX];
    if (!getenv("BOOKMARKS")) mkdir(BOOKMARK_DIR);         // it may exist already
    if (snprintf(other, sizeof other, "%s.new", file_name()) >= (int)sizeof other) return false;
    FILE *f = fopen(other, "wb");
    if (!f) return false;
    bool ok = fwrite(a, 1, a_size, f) == a_size && fputs(b, f) >= 0 && fputs(c, f) >= 0;
    if (fclose(f) != 0) ok = false;
    if (ok) {
        remove(file_name());
        ok = rename(other, file_name()) == 0;
    } else {
        remove(other);
    }
    return ok;
}

static char *add(char *to, const char *s)
{
    return strcpy(to, s) + strlen(s);
}

// For HTML. The caller frees the result
static char *escape(const char *s)
{
    char *result = malloc(strlen(s) * 6 + 1), *to = result;
    if (!result) return 0;
    for (; *s; s++) {
        switch (*s) {
            case '&':  to = add(to, "&amp;"); break;
            case '<':  to = add(to, "&lt;"); break;
            case '>':  to = add(to, "&gt;"); break;
            case '"':  to = add(to, "&quot;"); break;
            case '\r':
            case '\n':
            case '\t': *to++ = ' '; break;
            default:   *to++ = *s;
        }
    }
    *to = 0;
    return result;
}

static void navigate(struct browser_window *bw, bool again)
{
    nsurl *url;
    char *address = unix_path_to_url(file_name(), "CP437");
    if (!address || nsurl_create(address, &url) != NSERROR_OK) {
        free(address);
        return;
    }
    free(address);
    if (!again) browser_window_navigate(bw, url, 0, BW_NAVIGATE_HISTORY, 0, 0, 0);
    else if (nsurl_compare(url, browser_window_access_url(bw), NSURL_COMPLETE))
        browser_window_reload(bw, true);
    nsurl_unref(url);
}

void bookmark_toggle(struct browser_window *bw)
{
    char message[PATH_MAX + 100], *link = 0;
    char *text = read_file();
    char *url = escape(nsurl_access(browser_window_access_url(bw)));
    const char *name = browser_window_get_title(bw);
    char *title = escape(name && *name ? name : nsurl_access(browser_window_access_url(bw)));
    bool ok = false, removed = false;
    if (text && url && title && (link = malloc(strlen(url) + strlen(title) + 40))) {
        sprintf(link, "href=\"%s\"", url);
        char *found = strstr(text, link);
        if (found) {
            // Without this line
            char *start = found, *end = found + strcspn(found, "\n");
            while (start > text && start[-1] != '\n') start--;
            if (*end) end++;
            ok = write_file(text, start - text, "", end);
            removed = true;
        } else {
            sprintf(link, "<li><a href=\"%s\">%s</a></li>\n", url, title);
            char *place = 0;
            for (char *p = text; (p = strstr(p, "</ul>")); p++) place = p;
            if (!place) place = text + strlen(text);
            ok = write_file(text, place - text, link, place);
        }
    }
    snprintf(message, sizeof message, !ok ? _("cannot write %s") :
             removed ? _("Bookmark removed from %s") : _("Bookmark added to %s"), file_name());
    show_message(message);
    if (ok) navigate(bw, true);
    free(link);
    free(title);
    free(url);
    free(text);
}

void bookmark_show(struct browser_window *bw)
{
    struct stat s;
    char *page = stat(file_name(), &s) != 0 ? new_page() : 0;
    bool ok = !page || write_file(page, strlen(page), "", "");
    free(page);
    if (!ok) {
        char message[PATH_MAX + 100];
        snprintf(message, sizeof message, _("cannot write %s"), file_name());
        show_message(message);
        return;
    }
    navigate(bw, false);
}
