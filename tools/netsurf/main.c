// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// main.c: starts the browser NetSurf. The browser itself is in libs/netsurf, its files
// are unchanged. NetSurf is under GPL 2 only, so the finished program is, too

#include <ctype.h>
#include <keyboard.h>
#include <netname.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <video.h>

#include <libnsfb.h>
#include <libnsfb_event.h>
#include <libnsfb_plot.h>

#include "utils/errors.h"
#include "utils/nsoption.h"
#include "utils/url.h"
#include "utils/nsurl.h"
#include "netsurf/browser.h"
#include "netsurf/browser_window.h"
#include "netsurf/fetch.h"
#include "netsurf/netsurf.h"
#include "desktop/browser_history.h"
#include "desktop/gui_table.h"
#include "framebuffer/fetch.h"
#include "framebuffer/gui.h"
#include "framebuffer/fbtk.h"

#include "retrodos/download.h"
#include "retrodos/keys.h"
#include "retrodos/unix.h"

// Laying out nested tables needs more than the usual 128 KB
unsigned _stklen = 0x200000;

int netsurf_main(int argc, char **argv);        // main() from NetSurf, see build.mk

static void usage(void)
{
    printf("Web browser NetSurf\n\n"
           "netsurf [-w WIDTH -h HEIGHT] [FILE or ADDRESS]\n"
           "netsurf ? WORDS          search the web\n\n"
           "Without -w and -h it uses the largest screen possible. It shows\n"
           "HTML, text, and pictures in PNG, JPEG, GIF, WebP, BMP, ICO and SVG.\n\n"
           "Ctrl-Q: quit, Ctrl-L: address bar, F5: reload, Esc: stop,\n"
           "Alt-Left and Alt-Right: back and forward,\n"
           "F3 and F4: smaller and larger, F2: normal size,\n"
           "Ctrl-D: add or remove a bookmark, Ctrl-B: show the bookmarks,\n"
           "Ctrl-S: save the page or picture\n\n"
           "Files are saved in the current directory, or in that from DOWNLOADS. The\n"
           "variable BOOKMARKS can contain the name of another file for them.\n");
}

// ---- Addresses ----

int __real_fbtk_keycode_to_ucs4(int code, fbtk_modifier_type modifiers);

// The address bar of NetSurf stores one byte for every character, so umlauts arrive as
// Latin-1. Returns 0 if s is UTF-8 already
static char *utf8_from_latin1(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        int more = *p < 0x80 ? 0 : *p >= 0xF0 ? 3 : *p >= 0xE0 ? 2 : *p >= 0xC0 ? 1 : -1;
        p++;
        for (; more > 0 && (*p & 0xC0) == 0x80; more--) p++;
        if (more) break;
        if (!*p) return 0;
    }
    if (!*s) return 0;
    char *utf8 = malloc(strlen(s) * 2 + 1), *to = utf8;
    if (!utf8) return 0;
    for (p = (const unsigned char *)s; *p; p++) {
        if (*p < 0x80) {
            *to++ = *p;
        } else {
            *to++ = 0xC0 | *p >> 6;
            *to++ = 0x80 | (*p & 0x3F);
        }
    }
    *to = 0;
    return utf8;
}

// Does it begin with "http:" or the like? The name of a server can have a colon, too,
// but then a number follows
static bool has_scheme(const char *s)
{
    size_t n = strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+-.");
    return n > 0 && s[n] == ':' && !isdigit((unsigned char)s[n + 1]);
}

// Many servers only want https. Devices at home often do not have it: they have a number
// or a name without a dot
static char *with_scheme(const char *s)
{
    size_t n = strcspn(s, "/?#");
    bool secure = memchr(s, '.', n) && !memchr(s, ':', n) && strspn(s, "0123456789.") < n;
    size_t size = strlen(s) + sizeof "https://";
    char *address = malloc(size);
    if (address) snprintf(address, size, "%s://%s", secure ? "https" : "http", s);
    return address;
}

// Is it not an address, but words to look for? A question mark in front makes it sure
static bool is_search(const char *s)
{
    size_t name = strcspn(s, "/?#"), word = strcspn(s, " ");
    if (*s == '?') return true;
    if (!*s) return false;
    if (has_scheme(s)) {                    // "define: word" is none
        return s[word] && !strstr(s, "://") && strnicmp(s, "file:", 5) != 0 &&
               strnicmp(s, "data:", 5) != 0;
    }
    if (word < name) return s[word + strspn(s + word, " ")] != 0;
    if (s[name] || memchr(s, '.', name) || memchr(s, ':', name)) return false;
    // One word: perhaps a device at home from the file hosts
    struct net_query q;
    char host[NET_NAME];
    if (word >= sizeof host) return true;
    snprintf(host, sizeof host, "%.*s", (int)word, s);
    net_query_start(&q, host, 0);           // asks nobody yet
    bool known = q.result > 0;
    net_query_end(&q);
    return !known;
}

// The address of the search engine with the words instead of %s, 0 = no memory
static char *search_address(const char *s)
{
    char engine[512] = "https://html.duckduckgo.com/html/?q=%s", line[512];
    char *words[NET_WORDS], *escaped;
    FILE *f = fopen(NET_CONFIG "netsurf.conf", "r");
    if (f) {
        int n;
        while ((n = net_config_line(f, line, sizeof line, words)))
            if (n >= 2 && stricmp(words[0], "search") == 0 && strstr(words[1], "%s"))
                strcpy(engine, words[1]);
        fclose(f);
    }
    if (*s == '?') s++;
    s += strspn(s, " ");
    if (url_escape(s, true, 0, &escaped) != NSERROR_OK) return 0;
    char *place = strstr(engine, "%s");
    size_t size = strlen(engine) + strlen(escaped) + 1;
    char *address = malloc(size);
    if (address)
        snprintf(address, size, "%.*s%s%s", (int)(place - engine), engine, escaped, place + 2);
    free(escaped);
    return address;
}

// gui.c calls this one instead of nsurl_create, see build.mk. What the user types can also
// be a path like a:\dir\page.htm, only the name of a server, or words to look for
nserror netsurf_address(const char *s, nsurl **url)
{
    char *utf8 = utf8_from_latin1(s), *address = 0;
    if (utf8) s = utf8;
    s += strspn(s, " ");
    if (unix_is_dos_path(s)) address = unix_path_to_url(s, "UTF-8");
    else if (is_search(s)) address = search_address(s);
    else if (*s && !has_scheme(s)) address = with_scheme(s);
    nserror error = nsurl_create(address ? address : s, url);
    // From now on the keys are for the page, such as Page Down
    if (error == NSERROR_OK && window_list) fbtk_set_focus(window_list->browser);
    free(address);
    free(utf8);
    return error;
}

// ---- Settings ----

// gui.c calls these two instead of netsurf_register and nsoption_init, see build.mk
nserror netsurf_tables(struct netsurf_table *table)
{
    table->download = download_table;
    return netsurf_register(table);
}

// Most pages expect that normal text is 16 pixels high. The file Choices, which NetSurf
// reads afterwards, can change that
nserror netsurf_options(nsoption_set_default_t *defaults, struct nsoption_s **options,
                        struct nsoption_s **usual)
{
    nserror error = nsoption_init(defaults, options, usual);
    if (error == NSERROR_OK) nsoption_set_int(font_size, 120);
    return error;
}

// ---- Scrolling ----

// gui.c calls this one instead of browser_window_get_extents, see build.mk. For pages
// that are smaller than the window it would scroll to a place above the page otherwise
nserror netsurf_get_extents(struct browser_window *bw, bool scaled, int *width, int *height)
{
    nserror error = browser_window_get_extents(bw, scaled, width, height);
    for (struct gui_window *w = window_list; w && error == NSERROR_OK; w = w->next) {
        if (w->bw != bw) continue;
        if (*width < fbtk_get_width(w->browser)) *width = fbtk_get_width(w->browser);
        if (*height < fbtk_get_height(w->browser)) *height = fbtk_get_height(w->browser);
    }
    return error;
}

// ---- Drawing ----

int __real_fbtk_redraw(fbtk_widget_t *widget);

// NetSurf draws after every key, and with several moving pictures that takes a while. So
// first take all the keys that are waiting, as long as the user still sees something
int __wrap_fbtk_redraw(fbtk_widget_t *widget)
{
    static uint64_t last;
    if (key_ready() && net_micros() - last < 100000) return 0;
    int result = __real_fbtk_redraw(widget);
    last = net_micros();
    return result;
}

// ---- Kinds of files ----

static const char *(*usual_type)(const char *path);

// NetSurf takes everything it does not know for HTML
static const char *file_type(const char *path)
{
    static const char *const text[] = {
        "txt", "bas", "bat", "c", "h", "md", "ini", "log", "conf", "asm", "s", "ids",
    };
    static const char *const other[] = {
        "com", "exe", "img", "zip", "gz", "bz2", "xz", "tar", "mgc", "mo", "hlp", "pdf",
    };
    static const struct { const char *end, *type; } images[] = {
        { "webp", "image/webp" }, { "ico", "image/x-icon" }, { "jpe", "image/jpeg" },
        { "jfif", "image/jpeg" }, { "svg", "image/svg+xml" },
    };
    const char *name = strrchr(path, '/'), *end = strrchr(path, '.');
    if (end && (!name || end > name)) {
        for (size_t i = 0; i < sizeof text / sizeof *text; i++)
            if (stricmp(end + 1, text[i]) == 0) return "text/plain";
        for (size_t i = 0; i < sizeof images / sizeof *images; i++)
            if (stricmp(end + 1, images[i].end) == 0) return images[i].type;
        for (size_t i = 0; i < sizeof other / sizeof *other; i++)
            if (stricmp(end + 1, other[i]) == 0) return "application/octet-stream";
    }
    return usual_type(path);
}

// ---- Keys ----

int __wrap_fbtk_keycode_to_ucs4(int code, fbtk_modifier_type modifiers)
{
    return code >= KEY_CHARACTER ? code - KEY_CHARACTER
                                 : __real_fbtk_keycode_to_ucs4(code, modifiers);
}

// step = 0: normal size
static void zoom(struct gui_window *w, float step)
{
    char text[20];
    browser_window_set_scale(w->bw, step ? step : 1, step == 0);
    snprintf(text, sizeof text, "%.0f %%", browser_window_get_scale(w->bw) * 100);
    show_message(text);
}

int netsurf_shortcut(int c, int scan, int modifiers)
{
    struct gui_window *w = window_list;
    if (!w) return 0;
    if (c == CTRL_KEY('l')) {
        fbtk_set_focus(w->url);
    } else if (c == 0x1B) {
        if (browser_window_stop_available(w->bw)) browser_window_stop(w->bw);
        else return download_stop();
    } else if (c == CTRL_KEY('d')) {
        bookmark_toggle(w->bw);
    } else if (c == CTRL_KEY('b')) {
        bookmark_show(w->bw);
    } else if (c == CTRL_KEY('s')) {
        download_page(w->bw);
    } else if (c) {
        return 0;
    } else if (scan == 0x3C) {                          // F2
        zoom(w, 0);
    } else if (scan == 0x3D) {                          // F3
        zoom(w, -0.1f);
    } else if (scan == 0x3E) {                          // F4
        zoom(w, 0.1f);
    } else if (scan == 0x3F) {                          // F5
        if (browser_window_reload_available(w->bw)) browser_window_reload(w->bw, true);
    } else if (scan == 0x4B && modifiers & KEY_ALT) {
        if (browser_window_history_back_available(w->bw))
            browser_window_history_back(w->bw, false);
    } else if (scan == 0x4D && modifiers & KEY_ALT) {
        if (browser_window_history_forward_available(w->bw))
            browser_window_history_forward(w->bw, false);
    } else {
        return 0;
    }
    return 1;
}

// ---- Start ----

int main(int argc, char **argv)
{
    static char *args[64 + 10];
    char resources[512];
    int count = 0, i = 1;

    if (argc > 1 && strcmp(argv[1], "/?") == 0) {
        usage();
        return 0;
    }
    // The files of NetSurf are in a directory next to the program
    struct stat s;
    char *end = strrchr(argv[0], '\\');
    int dir = end ? (int)(end + 1 - argv[0]) : 0;
    static const char *const needed[] = { "default.css", "fonts\\DejaVuSans.ttf" };
    for (int n = 0; n < 2; n++) {
        snprintf(resources, sizeof resources, "%.*snetsurf\\%s", dir, argv[0], needed[n]);
        if (stat(resources, &s) != 0) {
            printf("%s is missing.\n", resources);
            return 1;
        }
    }
    resources[dir + sizeof "netsurf"] = 0;              // only the directory
    unix_set_resources(resources);

    usual_type = framebuffer_fetch_table->filetype;
    framebuffer_fetch_table->filetype = file_type;

    browser_set_dpi(96);                // so that pictures keep their size

    // -v for messages on the serial port has to be the first one
    args[count++] = argv[0];
    if (i < argc && strcmp(argv[i], "-v") == 0) args[count++] = argv[i++];
    args[count++] = "-f";
    args[count++] = "retrodos";                         // see surface.c
    // As large as possible, unless the user wants something else
    args[count++] = "-w";
    args[count++] = "1920";
    args[count++] = "-h";
    args[count++] = "1200";
    for (; i < argc; i++) {
        char *arg = argv[i];
        if (arg[0] == '-') {
            if (strcmp(arg, "-w") != 0 && strcmp(arg, "-h") != 0 && strncmp(arg, "--", 2)) {
                usage();
                return 1;
            }
            args[count++] = arg;
            if (arg[1] != '-' && i + 1 < argc) args[count++] = argv[++i];
        } else if (arg[0] == '?') {                     // all the rest is the question
            static char question[512];
            for (; i < argc; i++) {
                size_t n = strlen(question);
                snprintf(question + n, sizeof question - n, "%s%s", n ? " " : "", argv[i]);
            }
            args[count++] = strdup(unix_message(question));
        } else if (unix_is_dos_path(arg) || !strchr(arg, ':')) {
            if (stat(arg, &s) != 0) {
                // No such file, but perhaps a server
                if (strchr(arg, '.') && !strchr(arg, '\\')) {
                    args[count++] = arg;
                    continue;
                }
                printf("%s not found.\n", arg);
                return 1;
            }
            args[count++] = unix_path_to_url(arg, "CP437");
            if (!args[count - 1]) {
                printf("Not enough memory.\n");
                return 1;
            }
        } else {
            args[count++] = arg;
        }
    }
    args[count] = 0;
    int code = netsurf_main(count, args);
    video_graphics(0);
    download_quit();
    return code;
}
