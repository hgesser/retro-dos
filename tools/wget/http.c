// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// http.c: ask a web server for a file, HTTP/1.1 (RFC 9112)

#include <ctype.h>
#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "http.h"
#include "stream.h"

#define REDIRECTS   10
#define LINE_SIZE   4096
#define LINES       200                 // more headers than this are nonsense

static char     buffer[16384];          // received, but not used yet
static unsigned at, end;

static int64_t size;                    // of the file, -1 = not known
static int64_t left;                    // of the file or of this chunk
static int     chunked;                 // it comes in parts with their size in front
static int     first_chunk, done;

static int error(const char *text)
{
    fprintf(stderr, "wget: %s\n", text);
    return -1;
}

// ---- Addresses ----

int url_parse(struct url *url, const char *text)
{
    const char *start = strstr(text, "://");
    size_t before = strcspn(text, "/?#");
    url->secure = 0;
    if (start && start < text + before) {   // the first "/" belongs to "://"
        url->secure = strnicmp(text, "https://", 8) == 0;
        if (!url->secure && strnicmp(text, "http://", 7) != 0) {
            error(_("only addresses with http:// or https:// are possible"));
            return 0;
        }
        text = start + 3;
    }
    size_t length = strcspn(text, "/?#");
    size_t host = 0;
    while (host < length && text[host] != ':') host++;
    int ok = host > 0 && host < sizeof url->host;
    for (size_t i = 0; ok && i < host; i++)
        ok = isalnum((unsigned char)text[i]) || strchr("-._", text[i]);
    url->port = url->secure ? 443 : 80;
    if (ok && host < length) {
        char *rest;
        ok = isdigit((unsigned char)text[host + 1]);
        unsigned long port = ok ? strtoul(&text[host + 1], &rest, 10) : 0;
        ok = ok && rest == &text[length] && port >= 1 && port <= 65535;
        url->port = port;
    }
    if (ok) {
        memcpy(url->host, text, host);
        url->host[host] = 0;
        text += length;
        size_t path = strcspn(text, "#");
        ok = path + 2 <= sizeof url->path;
        // Spaces and the like would damage the question
        for (size_t i = 0; ok && i < path; i++)
            ok = (unsigned char)text[i] > ' ' && (unsigned char)text[i] < 0x7F;
        if (ok) snprintf(url->path, sizeof url->path, "%s%.*s",
                         *text == '/' ? "" : "/", (int)path, text);
    }
    if (!ok) error(_("the address is not valid"));
    return ok;
}

// The server names another address, perhaps only the part that differs
static int follow(struct url *url, const char *to)
{
    char text[2 * URL_SIZE + 300];
    const char *scheme = url->secure ? "https" : "http";
    if (strstr(to, "://") && strcspn(to, ":") < strcspn(to, "/?#"))
        return url_parse(url, to);
    if (to[0] == '/' && to[1] == '/') {
        snprintf(text, sizeof text, "%s:%s", scheme, to);
        return url_parse(url, text);
    }
    size_t keep = strcspn(url->path, "?");
    if (*to == '/') keep = 0;
    else if (*to != '?')
        while (keep > 0 && url->path[keep - 1] != '/') keep--;
    snprintf(text, sizeof text, "%s://%s:%u%.*s%s", scheme, url->host, url->port, (int)keep,
             url->path, to);
    return url_parse(url, text);
}

// ---- Receiving ----

static int fill(void)                   // as stream_read
{
    int n = stream_read(buffer, sizeof buffer);
    at = 0;
    end = n > 0 ? n : 0;
    return n;
}

// Line without its end. Returns the length, negative = error. What does not fit is
// left out
static int read_line(char *line)
{
    int n = 0;
    for (;;) {
        if (at == end) {
            int r = fill();
            if (r < 0) return r;
            if (r == 0) return error(_("the connection was interrupted"));
        }
        char c = buffer[at++];
        if (c == '\n') break;
        if (n < LINE_SIZE - 1) line[n++] = c;
    }
    if (n > 0 && line[n - 1] == '\r') n--;
    line[n] = 0;
    return n;
}

// "Name: value", returns the value, 0 = another name
static char *header(char *line, const char *name)
{
    size_t n = strlen(name);
    if (strnicmp(line, name, n) != 0 || line[n] != ':') return 0;
    line += n + 1;
    while (*line == ' ' || *line == '\t') line++;
    for (n = strlen(line); n > 0 && isspace((unsigned char)line[n - 1]); n--)
        line[n - 1] = 0;
    return line;
}

// Send the question and read everything up to the content. Returns the status, for
// example 200, negative = error
static int ask(const struct url *url, char *location)
{
    static char text[URL_SIZE + 600], line[LINE_SIZE];
    char port[8] = "";
    if (url->port != (url->secure ? 443 : 80)) snprintf(port, sizeof port, ":%u", url->port);
    int length = snprintf(text, sizeof text,
                          "GET %s HTTP/1.1\r\nHost: %s%s\r\n"
                          "User-Agent: wget (Retro-DOS)\r\nAccept: */*\r\n"
                          "Accept-Encoding: identity\r\nConnection: close\r\n\r\n",
                          url->path, url->host, port);
    at = end = 0;
    if (stream_open(url->host, url->port, url->secure) < 0) return -1;
    if (stream_write(text, length) < 0) return -1;

    int status;
    do {                                // 1xx = the real answer follows
        int minor;
        if (read_line(line) < 0) return -1;
        if (sscanf(line, "HTTP/1.%d %3d", &minor, &status) != 2 || status < 100)
            return error(_("this is not a web server"));
        const char *reason = strchr(line, ' ');
        if (status >= 400) fprintf(stderr, _("wget: the server answers:%s\n"), reason);

        size = -1;
        chunked = 0;
        *location = 0;
        for (int n = 0;; n++) {
            int r = read_line(line);
            if (r < 0) return -1;
            if (r == 0) break;
            if (n == LINES) return error(_("this is not a web server"));
            char *value;
            if ((value = header(line, "Content-Length"))) {
                char *rest;
                size = isdigit((unsigned char)*value) ? strtoll(value, &rest, 10) : -1;
                if (size < 0 || *rest)
                    return error(_("the server sends a wrong size"));
            } else if ((value = header(line, "Transfer-Encoding"))) {
                if (stricmp(value, "chunked") != 0)
                    return error(_("the server uses an unknown encoding"));
                chunked = 1;
            } else if ((value = header(line, "Content-Encoding"))) {
                if (*value && stricmp(value, "identity") != 0)
                    return error(_("the server uses an unknown encoding"));
            } else if ((value = header(line, "Location"))) {
                snprintf(location, URL_SIZE, "%s", value);
            }
        }
    } while (status < 200);
    if (chunked) size = -1;
    left = chunked ? 0 : size;
    first_chunk = 1;
    done = size == 0;
    return status;
}

int http_open(struct url *url)
{
    static char location[URL_SIZE];
    for (int i = 0; i <= REDIRECTS; i++) {
        int status = ask(url, location);
        if (status == 200) return 0;
        http_close();
        if (status < 0 || status >= 400) return -1;
        if (status < 300 || !*location || status == 304) {
            fprintf(stderr, _("wget: unexpected answer %d of the server\n"), status);
            return -1;
        }
        fprintf(stderr, _("The server sends us to %s\n"), location);
        if (!follow(url, location)) return -1;
    }
    return error(_("the server sends us on again and again"));
}

int64_t http_size(void)
{
    return size;
}

// Read the size of the next chunk, it is hexadecimal. 0 = OK
static int next_chunk(void)
{
    static char line[LINE_SIZE];
    if (!first_chunk) {                 // there is a line end behind the last one
        int r = read_line(line);
        if (r < 0) return r;
        if (r > 0) return error(_("the server sends a wrong size"));
    }
    first_chunk = 0;
    if (read_line(line) < 0) return -1;
    size_t digits = strspn(line, "0123456789abcdefABCDEF");
    if (digits < 1 || digits > 15 || (line[digits] && !strchr("; \t", line[digits])))
        return error(_("the server sends a wrong size"));
    left = strtoll(line, 0, 16);
    if (left == 0) done = 1;            // what may follow does not matter to us
    return 0;
}

int http_read(void *data, unsigned room)
{
    if (!done && chunked && left == 0 && next_chunk() < 0) return -1;
    if (done) return 0;
    if (left >= 0 && room > left) room = left;
    int n;
    if (at < end) {
        n = end - at < room ? end - at : room;
        memcpy(data, &buffer[at], n);
        at += n;
    } else {
        n = stream_read(data, room);
        if (n < 0) return n;
    }
    if (n == 0) {                       // without a size, this is the usual end
        if (left > 0) return error(_("the connection was interrupted"));
        done = 1;
    } else if (left > 0) {
        left -= n;
        if (left == 0 && !chunked) done = 1;
    }
    return n;
}

void http_close(void)
{
    stream_close();
}
