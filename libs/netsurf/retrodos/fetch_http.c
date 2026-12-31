// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// fetch_http.c: fetches http and https for NetSurf, instead of content/fetchers/curl.c.
// HTTP/1.1, RFC 9110 and 9112
//
// NetSurf asks for several files at the same time and calls poll() again and again.
// Every request then goes as far as possible without waiting. Afterwards its connection
// stays open for a while, for the next file from the same server

#include <ctype.h>
#include <libintl.h>
#include <netname.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>
#include <nsutils/base64.h>

#include "bdos.h"
#include "cp437.h"
#include "secure.h"

#include "utils/corestrings.h"
#include "utils/messages.h"
#include "utils/nsoption.h"
#include "utils/nsurl.h"
#include "utils/string.h"
#include "utils/url.h"
#include "utils/useragent.h"
#include "utils/errors.h"
#include "netsurf/ssl_certs.h"
#include "netsurf/url_db.h"
#include "content/fetch.h"
#include "content/fetchers.h"
#include "content/fetchers/curl.h"
#include "content/urldb.h"

#define WAITING         SECURE_WAIT
#define ACTIVE          10              // requests, there are 16 connections in all
#define IDLE            5               // connections without a request
#define IDLE_TIME       20000000        // microseconds
#define CONNECT_TIMEOUT 10000000        // for every address of the server
#define ANSWER_TIMEOUT  60000000        // without any news
#define POLL_TIME       20000           // then let the user do something
#define PROGRESS_TIME   500000
#define BUFFER          65536           // no line of a header may be longer
#define HEADER_LIMIT    (1 << 20)       // all of them
#define NAMES           64
#define NAME_TIME       300000000       // ask the DNS server again after this time
#define NAME_ERROR_TIME 5000000

struct name {                           // of a server, with its addresses
    struct name *next;
    struct net_query query;
    int      result;                    // as net_query_step, NET_WAITING = still looking
    uint64_t since;
};

struct connection {
    struct connection *next;            // only idle ones are in a list
    char    *host;
    unsigned port;
    bool     encrypted, check, old;
    bool     used;                      // at least one answer has come
    int      socket;
    struct secure *secure;
    uint64_t since;
    size_t   at, end;                   // received, but not used yet
    uint8_t  in[BUFFER + 1];
};

struct text {
    char  *data;
    size_t size, room;
    bool   failed;
};

enum state { LOOK_UP, CONNECT, HANDSHAKE, SEND, HEADERS, BODY, DONE };
enum body  { NO_BODY, WITH_SIZE, UNTIL_END, CHUNK_SIZE, CHUNK, CHUNK_END, TRAILER };

struct request {
    struct request *next;               // active ones
    struct fetch *parent;
    nsurl   *url;
    char    *host;
    unsigned port;
    bool     encrypted, check, old, only_2xx, post;
    struct text extra;                  // headers from NetSurf
    struct text content;                // of a form
    char    *content_type;

    enum state state;
    struct connection *connection;
    int      address;                   // this one of the server is next
    uint64_t since;                     // the last news
    struct text question;
    size_t   sent;

    int      status;                    // 0 = its line has not come yet
    size_t   header_size;
    bool     certificates_shown, keep;
    char    *location, *realm;
    enum body body;
    int64_t  left, size, received;      // size: -1 = not known
    bool     packed, packed_end;
    z_stream inflate;
    uint64_t shown;                     // progress

    bool     aborted;
    fetch_msg_type result;              // DONE: tell NetSurf this, FETCH_PROGRESS = nothing
    const char *error;
};

static struct name       *names;
static struct connection *idle;
static struct request    *active;
static int                schemes;
static bool               polling;

// ---- Text ----

static void add(struct text *t, const void *data, size_t size)
{
    if (t->failed || size == 0) return;
    if (size > t->room - t->size) {
        size_t room = (t->size + size) * 2 + 256;
        char *larger = realloc(t->data, room);
        if (!larger) {
            t->failed = true;
            return;
        }
        t->data = larger;
        t->room = room;
    }
    memcpy(t->data + t->size, data, size);
    t->size += size;
}

static void add_text(struct text *t, const char *s)
{
    add(t, s, strlen(s));
}

static void add_header(struct text *t, const char *name, const char *value)
{
    add_text(t, name);
    add_text(t, ": ");
    // Nobody must be able to begin a line of their own
    add(t, value, strcspn(value, "\r\n"));
    add_text(t, "\r\n");
}

// Our messages are in CP437, NetSurf wants UTF-8
static const char *message(const char *text)
{
    static char utf8[400];
    size_t n = 0;
    for (const unsigned char *s = (const unsigned char *)text; *s && n < sizeof utf8 - 4; s++) {
        unsigned c = *s < 0x80 ? *s : cp437_to_unicode(*s);
        if (c < 0x80) {
            utf8[n++] = c;
        } else if (c < 0x800) {
            utf8[n++] = 0xC0 | c >> 6;
            utf8[n++] = 0x80 | (c & 0x3F);
        } else {
            utf8[n++] = 0xE0 | c >> 12;
            utf8[n++] = 0x80 | (c >> 6 & 0x3F);
            utf8[n++] = 0x80 | (c & 0x3F);
        }
    }
    utf8[n] = 0;
    return utf8;
}

static const char *error_message(int error)
{
    const char *text = secure_message(error);
    if (text) return text;
    switch (error) {
        case ERR_NO_ANSWER: return _("the server does not answer");
        case ERR_REFUSED:   return _("the server refuses the connection");
        case ERR_BROKEN:    return _("the connection was interrupted");
        default:            return net_message(error);
    }
}

// ---- Names ----

static struct name *find_name(const char *host)
{
    int count = 0;
    struct name **p = &names, *n;
    while ((n = *p)) {
        uint64_t age = net_micros() - n->since;
        bool old = n->result != NET_WAITING
                   && (age > (n->result > 0 ? NAME_TIME : NAME_ERROR_TIME) || count >= NAMES);
        if (old) {
            *p = n->next;
            free(n);
            continue;
        }
        if (strcasecmp(n->query.name, host) == 0) return n;
        count++;
        p = &n->next;
    }
    n = calloc(1, sizeof *n);
    if (!n) return 0;
    net_query_start(&n->query, host, 0);
    if (n->query.result == ERR_TOO_MANY) {      // sockets, try again later
        free(n);
        return 0;
    }
    n->result = NET_WAITING;
    n->since = net_micros();
    n->next = names;
    return names = n;
}

static int look_up(struct name *n)
{
    if (n->result == NET_WAITING) {
        n->result = net_query_step(&n->query, 0);
        n->since = net_micros();
    }
    return n->result;
}

// ---- Connections ----

static void close_connection(struct connection *c)
{
    if (!c) return;
    secure_close(c->secure);
    if (c->socket >= 0) bdos_call(0x115, c->socket);
    free(c->host);
    free(c);
}

static struct connection *open_connection(const struct request *r, const uint8_t *ip,
                                          int *error)
{
    struct connection *c = malloc(sizeof *c);
    *error = SECURE_MEMORY;
    if (!c) return 0;
    memset(c, 0, offsetof(struct connection, in));
    c->socket = -1;
    c->host = strdup(r->host);
    if (!c->host) {
        close_connection(c);
        return 0;
    }
    c->port = r->port;
    c->encrypted = r->encrypted;
    c->check = r->check;
    c->old = r->old;
    c->since = net_micros();
    struct tcp_connect to = { .port = r->port };
    memcpy(to.ip, ip, 4);
    c->socket = *error = (int)bdos_call(0x112, (uint64_t)&to);
    if (c->socket >= 0) return c;
    close_connection(c);
    return 0;
}

static int state_of(const struct connection *c, struct tcp_info *info)
{
    *info = (struct tcp_info){ .socket = c->socket };
    int r = (int)bdos_call(0x119, (uint64_t)info);
    return r ? r : info->error;
}

// Number of bytes, 0 = end, negative = error or WAITING
static int receive(struct connection *c)
{
    if (c->at > 0) {
        memmove(c->in, c->in + c->at, c->end - c->at);
        c->end -= c->at;
        c->at = 0;
    }
    size_t room = BUFFER - c->end;
    int n;
    if (room == 0) return WAITING;
    if (c->secure) {
        n = secure_read(c->secure, c->in + c->end, room);
    } else {
        struct tcp_data d = { .socket = c->socket, .size = room, .data = c->in + c->end };
        n = (int)bdos_call(0x114, (uint64_t)&d);
        if (n == ERR_NO_ANSWER) return WAITING;
        if (n == 0) n = d.size;
    }
    if (n > 0) c->end += n;
    return n;
}

static int transmit(struct connection *c, const char *data, size_t size)
{
    if (c->secure) return secure_write(c->secure, data, size);
    struct tcp_info info;
    int r = state_of(c, &info);
    if (r != 0) return r;
    if (size > info.room) size = info.room;
    if (size == 0) return WAITING;
    struct tcp_data d = { .socket = c->socket, .size = size, .data = (void *)data };
    r = (int)bdos_call(0x113, (uint64_t)&d);
    return r == 0 ? (int)size : r == ERR_NO_ANSWER ? WAITING : r;
}

static void close_idle(int keep)
{
    struct connection **p = &idle, *c;
    while ((c = *p)) {
        if (keep-- > 0 && net_micros() - c->since < IDLE_TIME) {
            p = &c->next;
        } else {
            *p = c->next;
            close_connection(c);
        }
    }
}

static void put_idle(struct connection *c)
{
    c->used = true;
    c->since = net_micros();
    c->next = idle;
    idle = c;
    close_idle(IDLE);
}

static struct connection *take_idle(const struct request *r)
{
    close_idle(IDLE);
    for (struct connection **p = &idle, *c; (c = *p); p = &c->next) {
        if (c->port != r->port || c->encrypted != r->encrypted || c->check != r->check
            || c->old != r->old || strcasecmp(c->host, r->host) != 0) continue;
        *p = c->next;
        struct tcp_info info;
        if (state_of(c, &info) == 0 && !info.finished && (c->secure || !info.received))
            return c;
        close_connection(c);
        return take_idle(r);
    }
    return 0;
}

// ---- The question ----

static void add_login(struct request *r)
{
    const char *login = urldb_get_auth_details(r->url, NULL);
    char *own = 0;
    lwc_string *user = nsurl_get_component(r->url, NSURL_USERNAME);
    lwc_string *password = nsurl_get_component(r->url, NSURL_PASSWORD);
    if (!login && user) {
        char *u = 0, *p = 0;
        if (url_unescape(lwc_string_data(user), lwc_string_length(user), 0, &u) == NSERROR_OK
            && (!password || url_unescape(lwc_string_data(password),
                                          lwc_string_length(password), 0, &p) == NSERROR_OK)
            && (own = malloc(strlen(u) + (p ? strlen(p) : 0) + 2)))
            sprintf(own, "%s:%s", u, p ? p : "");
        free(u);
        free(p);
        login = own;
    }
    uint8_t *encoded = 0;
    size_t size;
    if (login && nsu_base64_encode_alloc((const uint8_t *)login, strlen(login), &encoded,
                                         &size) == NSUERROR_OK) {
        add_text(&r->question, "Authorization: Basic ");
        add(&r->question, encoded, size);
        add_text(&r->question, "\r\n");
    }
    free(encoded);
    free(own);
    if (user) lwc_string_unref(user);
    if (password) lwc_string_unref(password);
}

static bool write_question(struct request *r)
{
    struct text *t = &r->question;
    char *path = 0, line[80];
    size_t length;
    if (nsurl_get(r->url, NSURL_PATH | NSURL_QUERY, &path, &length) != NSERROR_OK) return false;
    add_text(t, r->post ? "POST " : "GET ");
    if (*path != '/') add_text(t, "/");
    add(t, path, strcspn(path, " \r\n"));
    free(path);
    add_text(t, " HTTP/1.1\r\nHost: ");
    add_text(t, r->host);
    if (r->port != (r->encrypted ? 443 : 80)) {
        snprintf(line, sizeof line, ":%u", r->port);
        add_text(t, line);
    }
    add_text(t, "\r\n");
    add_header(t, "User-Agent", user_agent_string());
    add_header(t, "Accept", "*/*");
    add_header(t, "Accept-Encoding", "gzip");

    const char *language = nsoption_charp(accept_language);
    if (!language || !*language) {
        const char *lang = getenv("LANG");
        language = lang && strncasecmp(lang, "de", 2) == 0 ? "de, en;q=0.7" : "en";
    }
    add_text(t, "Accept-Language: ");
    add(t, language, strcspn(language, "\r\n"));
    add_text(t, ", *;q=0.1\r\n");
    if (nsoption_bool(do_not_track)) add_header(t, "DNT", "1");

    char *cookies = urldb_get_cookie(r->url, true);
    if (cookies && *cookies) add_header(t, "Cookie", cookies);
    free(cookies);
    add_login(r);
    add(t, r->extra.data, r->extra.size);
    if (r->post) {
        snprintf(line, sizeof line, "%zu", r->content.size);
        add_header(t, "Content-Type", r->content_type);
        add_header(t, "Content-Length", line);
    }
    add_text(t, "\r\n");
    add(t, r->content.data, r->content.size);
    return !t->failed;
}

// In quotation marks
static void add_quoted(struct text *t, const char *s)
{
    for (; *s; s++) {
        if (*s == '"')       add_text(t, "%22");
        else if (*s == '\r') add_text(t, "%0D");
        else if (*s == '\n') add_text(t, "%0A");
        else                 add(t, s, 1);
    }
}

static void add_file(struct text *t, const char *path)
{
    static uint8_t part[4096];
    FILE *f = fopen(path, "rb");
    size_t n;
    if (!f) {
        t->failed = true;
        return;
    }
    while ((n = fread(part, 1, sizeof part, f)) > 0) add(t, part, n);
    if (ferror(f)) t->failed = true;
    fclose(f);
}

// A form with files (multipart/form-data, RFC 7578)
static void write_parts(struct request *r, const struct fetch_multipart_data *part)
{
    char line[60];                      // does not occur in the content
    struct text *t = &r->content;
    snprintf(line, sizeof line, "----Retro-DOS%016llx%016llx",
             (unsigned long long)net_random(), (unsigned long long)net_random());
    for (; part; part = part->next) {
        add_text(t, "--");
        add_text(t, line);
        add_text(t, "\r\nContent-Disposition: form-data; name=\"");
        add_quoted(t, part->name);
        if (part->file) {
            const char *name = part->value;
            for (const char *s = name; *s; s++)
                if (*s == '/' || *s == '\\') name = s + 1;
            add_text(t, "\"; filename=\"");
            add_quoted(t, name);
            add_text(t, "\"\r\nContent-Type: application/octet-stream\r\n\r\n");
            if (*part->value) add_file(t, part->rawfile);
        } else {
            add_text(t, "\"\r\n\r\n");
            add_text(t, part->value);
        }
        add_text(t, "\r\n");
    }
    add_text(t, "--");
    add_text(t, line);
    add_text(t, "--\r\n");
    r->content_type = malloc(100);
    if (r->content_type)
        snprintf(r->content_type, 100, "multipart/form-data; boundary=%s", line);
}

// ---- The answer ----

static void tell(struct request *r, fetch_msg_type type, const void *data, size_t size)
{
    fetch_msg m = { .type = type };
    m.data.header_or_data.buf = data;
    m.data.header_or_data.len = size;
    fetch_send_callback(&m, r->parent);
}

static int finish(struct request *r, fetch_msg_type result, const char *error)
{
    r->state = DONE;
    r->result = result;
    r->error = error;
    return 1;
}

static int fail(struct request *r, int error)
{
    if (error == SECURE_CERTIFICATE) return finish(r, FETCH_CERT_ERR, 0);
    if (error == SECURE_REFUSED)     return finish(r, FETCH_SSL_ERR, 0);
    return finish(r, error == ERR_NO_ANSWER ? FETCH_TIMEDOUT : FETCH_ERROR,
                  message(error_message(error)));
}

static int nonsense(struct request *r, const char *text)
{
    return finish(r, FETCH_ERROR, message(text));
}

static void show_certificates(struct request *r)
{
    const struct cert_chain *chain = r->connection->secure
                                     ? secure_chain(r->connection->secure) : 0;
    if (r->certificates_shown || !chain) return;
    r->certificates_shown = true;
    fetch_msg m = { .type = FETCH_CERTS };
    m.data.chain = chain;
    fetch_send_callback(&m, r->parent);
}

// The value if the line has this name
static const char *header(const char *line, const char *name)
{
    size_t n = strlen(name);
    if (strncasecmp(line, name, n) != 0 || line[n] != ':') return 0;
    line += n + 1;
    return line + strspn(line, " \t");
}

// Without spaces and line end behind it
static char *copy_value(const char *value)
{
    size_t n = strlen(value);
    while (n > 0 && isspace((unsigned char)value[n - 1])) n--;
    char *copy = malloc(n + 1);
    if (copy) {
        memcpy(copy, value, n);
        copy[n] = 0;
    }
    return copy;
}

// Is this word in a list with commas?
static bool in_list(const char *value, const char *word)
{
    size_t n = strlen(word);
    while (*value) {
        value += strspn(value, " \t,");
        size_t length = strcspn(value, " \t,;\r\n");
        if (length == n && strncasecmp(value, word, n) == 0) return true;
        value += strcspn(value, ",");
    }
    return false;
}

static void read_realm(struct request *r, const char *value)
{
    for (; *value; value++) {
        if (strncasecmp(value, "realm=\"", 7) != 0) continue;
        value += 7;
        size_t n = strcspn(value, "\"\r\n");
        free(r->realm);
        r->realm = malloc(n + 1);
        if (!r->realm) return;
        memcpy(r->realm, value, n);
        r->realm[n] = 0;
        return;
    }
}

// line ends with "\r\n". Returns false if the answer is damaged
static bool read_header(struct request *r, const char *line)
{
    const char *v;
    if ((v = header(line, "Content-Length"))) {
        char *rest;
        int64_t size = isdigit((unsigned char)*v) ? strtoll(v, &rest, 10) : -1;
        if (size < 0 || size == INT64_MAX || rest[strspn(rest, " \t\r\n")]) return false;
        if (r->body == WITH_SIZE && size != r->size) return false;
        if (r->body == UNTIL_END) {     // chunks would count more
            r->body = WITH_SIZE;
            r->size = r->left = size;
        }
    } else if ((v = header(line, "Transfer-Encoding"))) {
        if (!in_list(v, "chunked")) return false;
        r->body = CHUNK_SIZE;
        r->size = -1;
        r->left = 0;
    } else if ((v = header(line, "Content-Encoding"))) {
        r->packed = in_list(v, "gzip") || in_list(v, "x-gzip") || in_list(v, "deflate");
    } else if ((v = header(line, "Connection"))) {
        if (in_list(v, "close")) r->keep = false;
    } else if ((v = header(line, "Location"))) {
        free(r->location);
        r->location = copy_value(v);
    } else if ((v = header(line, "WWW-Authenticate"))) {
        read_realm(r, v);
    } else if ((v = header(line, "Set-Cookie"))) {
        fetch_set_cookie(r->parent, v);
    }
    return true;
}

// Another request may use the connection if the whole answer has been read
static void let_go(struct request *r)
{
    struct connection *c = r->connection;
    r->connection = 0;
    if (c && r->status && r->body == NO_BODY && r->keep && !r->aborted && c->at == c->end)
        put_idle(c);
    else
        close_connection(c);
}

// All headers are here. As fetch_curl_process_headers
static int after_headers(struct request *r)
{
    struct connection *c = r->connection;
    int status = r->status;
    if (status == 204 || status == 304) r->body = NO_BODY;
    if (r->body == WITH_SIZE && r->left == 0) r->body = NO_BODY;
    fetch_set_http_code(r->parent, status);
    fetch_msg m;
    if (status == 304 && !r->post) {
        m.type = FETCH_NOTMODIFIED;
    } else if (status >= 300 && status < 400 && r->location) {
        m.type = FETCH_REDIRECT;
        m.data.redirect = r->location;
    } else if (status == 401) {
        m.type = FETCH_AUTH;
        m.data.auth.realm = r->realm;
    } else if (r->only_2xx && (status < 200 || status >= 300)) {
        m.type = FETCH_ERROR;
        m.data.error = messages_get("Not2xx");
    } else {
        if (r->body == NO_BODY) return finish(r, FETCH_FINISHED, 0);
        // 15 = the largest window, + 32 = find out whether it is gzip or zlib
        if (r->packed && inflateInit2(&r->inflate, 15 + 32) != Z_OK)
            return fail(r, SECURE_MEMORY);
        r->state = BODY;
        return 1;
    }
    // Nobody wants to see the content. The connection is of use only if it is here already
    if (r->body == WITH_SIZE && (uint64_t)r->left <= c->end - c->at) {
        c->at += r->left;
        r->body = NO_BODY;
    }
    let_go(r);                          // before NetSurf asks for the next page
    fetch_send_callback(&m, r->parent);
    return finish(r, FETCH_PROGRESS, 0);
}

// The next complete line with its end, 0 = not here yet
static char *next_line(struct connection *c, size_t *size)
{
    uint8_t *start = c->in + c->at, *end = memchr(start, '\n', c->end - c->at);
    if (!end) return 0;
    *size = end + 1 - start;
    c->at += *size;
    return (char *)start;
}

static int read_headers(struct request *r)
{
    struct connection *c = r->connection;
    size_t size;
    char *line;
    show_certificates(r);
    while (!r->aborted && (line = next_line(c, &size))) {
        char after = line[size];        // there is always room for one more byte
        line[size] = 0;
        r->header_size += size;
        if (r->header_size > HEADER_LIMIT) return nonsense(r, _("this is not a web server"));
        if (!r->status) {
            int minor;
            if (sscanf(line, "HTTP/1.%d %3d", &minor, &r->status) != 2 || r->status < 100)
                return nonsense(r, _("this is not a web server"));
            r->keep = minor >= 1;
            r->body = UNTIL_END;
            r->size = r->left = -1;
            r->packed = false;
        }
        bool last = line[strspn(line, "\r\n")] == 0;
        if (r->status >= 200) {
            tell(r, FETCH_HEADER, line, size);
            if (!last && !read_header(r, line))
                return nonsense(r, _("the server sends a wrong size"));
        }
        line[size] = after;
        if (last) {
            if (r->status >= 200) return r->aborted ? 1 : after_headers(r);
            r->status = 0;              // 1xx = the real answer follows
        }
    }
    if (c->at == 0 && c->end == BUFFER) return nonsense(r, _("this is not a web server"));
    return 0;
}

static void show_progress(struct request *r)
{
    char text[256];
    if (net_micros() - r->shown < PROGRESS_TIME) return;
    r->shown = net_micros();
    if (r->size > 0)
        snprintf(text, sizeof text, messages_get("Progress"),
                 human_friendly_bytesize(r->received), human_friendly_bytesize(r->size));
    else
        snprintf(text, sizeof text, messages_get("ProgressU"),
                 human_friendly_bytesize(r->received));
    fetch_msg m = { .type = FETCH_PROGRESS };
    m.data.progress = text;
    fetch_send_callback(&m, r->parent);
}

static void pass_on(struct request *r, const uint8_t *data, size_t size)
{
    static uint8_t out[BUFFER];
    r->received += size;
    show_progress(r);
    if (!r->packed) {
        if (!r->aborted) tell(r, FETCH_DATA, data, size);
        return;
    }
    r->inflate.next_in = (Bytef *)data;
    r->inflate.avail_in = size;
    while (!r->packed_end && !r->aborted) {
        r->inflate.next_out = out;
        r->inflate.avail_out = sizeof out;
        int result = inflate(&r->inflate, Z_NO_FLUSH);
        size_t n = sizeof out - r->inflate.avail_out;
        if (n > 0) tell(r, FETCH_DATA, out, n);
        // When it is damaged, NetSurf shows what we have up to there
        if (result != Z_OK && result != Z_BUF_ERROR) r->packed_end = true;
        if (r->inflate.avail_out > 0) break;    // it wants to have more
    }
}

// Use what has been received. Returns 1 if there was something
static int read_body(struct request *r)
{
    struct connection *c = r->connection;
    int something = 0;
    while (!r->aborted && r->state == BODY && c->at < c->end) {
        if (r->body == WITH_SIZE || r->body == UNTIL_END || r->body == CHUNK) {
            size_t part = c->end - c->at;
            if (r->body != UNTIL_END && (int64_t)part > r->left) part = r->left;
            const uint8_t *data = c->in + c->at;
            c->at += part;
            if (r->body != UNTIL_END) r->left -= part;
            pass_on(r, data, part);
            something = 1;
            if (r->body == UNTIL_END || r->left > 0) continue;
            if (r->body == CHUNK) {
                r->body = CHUNK_END;
            } else {
                r->body = NO_BODY;
                finish(r, FETCH_FINISHED, 0);
            }
            continue;
        }
        size_t size;
        const char *line = next_line(c, &size);
        if (!line) break;
        something = 1;
        bool empty = line[0] == '\n' || (line[0] == '\r' && line[1] == '\n');
        if (r->body == CHUNK_END) {
            if (!empty) return nonsense(r, _("the server sends a wrong size"));
            r->body = CHUNK_SIZE;
        } else if (r->body == CHUNK_SIZE) {
            size_t digits = strspn(line, "0123456789abcdefABCDEF");
            if (digits < 1 || digits > 15 || !strchr("; \t\r\n", line[digits]))
                return nonsense(r, _("the server sends a wrong size"));
            r->left = strtoll(line, 0, 16);
            r->body = r->left ? CHUNK : TRAILER;
        } else if (empty) {
            r->body = NO_BODY;
            finish(r, FETCH_FINISHED, 0);
        }
    }
    if (r->state == BODY && c->at == 0 && c->end == BUFFER)
        return nonsense(r, _("the server sends a wrong size"));
    return something;
}

// ---- Requests ----

static void drop_connection(struct request *r)
{
    close_connection(r->connection);
    r->connection = 0;
}

static int next_address(struct request *r, int error)
{
    drop_connection(r);
    struct name *n = find_name(r->host);
    r->address++;
    if (n && r->address < n->result) return 1;
    return fail(r, error);
}

static int connect_to(struct request *r)
{
    struct tcp_info info;
    int error;
    if (!r->connection) {
        struct name *n = find_name(r->host);
        if (!n || n->result <= r->address) {    // too old meanwhile
            r->address = 0;
            r->state = LOOK_UP;
            return 1;
        }
        r->connection = open_connection(r, n->query.ip[r->address], &error);
        if (r->connection) return 1;
        if (error != ERR_TOO_MANY) return next_address(r, error);
        if (!idle) return 0;            // wait until others have finished
        close_idle(0);
        return 1;
    }
    error = state_of(r->connection, &info);
    if (error == 0 && !info.connected) {
        if (net_micros() - r->connection->since < CONNECT_TIMEOUT) return 0;
        error = ERR_NO_ANSWER;
    }
    if (error != 0) return next_address(r, error);
    r->state = SEND;
    if (r->encrypted) {
        r->connection->secure = secure_open(r->connection->socket, r->host, r->check, r->old,
                                            &error);
        if (!r->connection->secure) return fail(r, error);
        r->state = HANDSHAKE;
    }
    return 1;
}

// The server may close an idle connection at the moment when we want to use it again.
// Then the question has not been answered, and we ask it once more
static int broken(struct request *r, int error)
{
    if (r->connection->used && !r->header_size && r->connection->end == 0 && !r->post) {
        drop_connection(r);
        r->sent = 0;
        r->state = LOOK_UP;
        return 1;
    }
    return fail(r, error);
}

// Go as far as possible without waiting. Returns 1 if something has happened
static int step(struct request *r)
{
    struct connection *c = r->connection;
    int n;
    switch (r->state) {
        case LOOK_UP: {
            struct name *name = find_name(r->host);
            if (!name) return 0;
            n = look_up(name);
            if (n == NET_WAITING) return 0;
            if (n < 0) return finish(r, FETCH_ERROR, message(net_message(n)));
            r->address = 0;
            r->state = CONNECT;
            return 1;
        }
        case CONNECT:
            return connect_to(r);
        case HANDSHAKE:
            n = secure_handshake(c->secure);
            if (n == WAITING) return 0;
            show_certificates(r);
            if (n != 0) return fail(r, n);
            r->state = SEND;
            return 1;
        case SEND:
            n = transmit(c, r->question.data + r->sent, r->question.size - r->sent);
            if (n == WAITING) return 0;
            if (n < 0) return broken(r, n);
            r->sent += n;
            if (r->sent == r->question.size) r->state = HEADERS;
            return 1;
        case HEADERS:
            n = receive(c);
            if (n == WAITING) return 0;
            if (n <= 0) return broken(r, n ? n : ERR_BROKEN);
            read_headers(r);
            if (r->state == BODY && !r->aborted) read_body(r);
            return 1;
        case BODY:
            n = receive(c);
            if (n == WAITING) return 0;
            if (n < 0 && !(n == ERR_BROKEN && r->body == UNTIL_END)) return fail(r, n);
            // Too early perhaps, but NetSurf can show what is there
            if (n <= 0) return finish(r, FETCH_FINISHED, 0);
            read_body(r);
            return 1;
        case DONE:
            break;
    }
    return 0;
}

static void remove_active(struct request *r)
{
    for (struct request **p = &active; *p; p = &(*p)->next)
        if (*p == r) {
            *p = r->next;
            return;
        }
}

// Removes the request from memory, too
static void end_request(struct request *r)
{
    remove_active(r);
    let_go(r);
    fetch_remove_from_queues(r->parent);
    if (!r->aborted && r->state == DONE && r->result != FETCH_PROGRESS) {
        fetch_msg m = { .type = r->result };
        m.data.error = r->error;
        fetch_send_callback(&m, r->parent);
    }
    fetch_free(r->parent);
}

// ---- What NetSurf calls ----

static bool http_initialise(lwc_string *scheme)
{
    (void)scheme;
    schemes++;
    return true;
}

static void http_finalise(lwc_string *scheme)
{
    (void)scheme;
    if (--schemes > 0) return;
    close_idle(0);
    while (names) {
        struct name *n = names;
        names = n->next;
        net_query_end(&n->query);
        free(n);
    }
    secure_quit();
}

static bool http_acceptable(const nsurl *url)
{
    return nsurl_has_component(url, NSURL_HOST);
}

static void http_free(void *request)
{
    struct request *r = request;
    if (r->state == BODY || r->state == DONE) inflateEnd(&r->inflate);
    if (r->url) nsurl_unref(r->url);
    free(r->host);
    free(r->extra.data);
    free(r->content.data);
    free(r->content_type);
    free(r->question.data);
    free(r->location);
    free(r->realm);
    free(r);
}

static void *http_setup(struct fetch *parent, nsurl *url, bool only_2xx, bool downgrade_tls,
                        const char *post, const struct fetch_multipart_data *parts,
                        const char **headers)
{
    struct request *r = calloc(1, sizeof *r);
    if (!r) return 0;
    r->parent = parent;
    r->url = nsurl_ref(url);
    r->only_2xx = only_2xx;
    r->old = downgrade_tls;
    lwc_string *part = nsurl_get_component(url, NSURL_SCHEME);
    if (part) {
        r->encrypted = lwc_string_length(part) == 5;    // only http and https come here
        lwc_string_unref(part);
    }
    part = nsurl_get_component(url, NSURL_PORT);
    r->port = part ? strtoul(lwc_string_data(part), 0, 10) : r->encrypted ? 443 : 80;
    if (part) lwc_string_unref(part);
    part = nsurl_get_component(url, NSURL_HOST);
    if (part) {
        r->host = strdup(lwc_string_data(part));
        lwc_string_unref(part);
    }
    for (; *headers; headers++) {
        add(&r->extra, *headers, strcspn(*headers, "\r\n"));
        add_text(&r->extra, "\r\n");
    }
    if (post) {
        r->post = true;
        add_text(&r->content, post);
        r->content_type = strdup("application/x-www-form-urlencoded");
    } else if (parts) {
        r->post = true;
        write_parts(r, parts);
    }
    if (!r->host || r->extra.failed || r->content.failed || (r->post && !r->content_type)) {
        http_free(r);
        return 0;
    }
    return r;
}

static bool http_start(void *request)
{
    struct request *r = request;
    int count = 0;
    for (struct request *other = active; other; other = other->next) count++;
    if (count >= ACTIVE) return false;  // it asks again later
    r->check = !r->encrypted || !urldb_get_cert_permissions(r->url);
    r->state = LOOK_UP;
    r->since = net_micros();
    if (!write_question(r)) {
        fail(r, SECURE_MEMORY);
    } else if (!r->post && (r->connection = take_idle(r))) {
        r->state = SEND;
    }
    r->next = active;
    active = r;
    return true;
}

static void http_abort(void *request)
{
    struct request *r = request;
    r->aborted = true;
    if (!polling) end_request(r);       // otherwise poll does that soon
}

static void http_poll(lwc_string *scheme)
{
    (void)scheme;
    if (polling) return;
    polling = true;
    uint64_t start = net_micros();
    bool more;
    do {
        more = false;
        for (struct request *r = active, *next; r; r = next) {
            if (!r->aborted && r->state != DONE) {
                if (step(r)) {
                    more = true;
                    r->since = net_micros();
                } else if (net_micros() - r->since > ANSWER_TIMEOUT) {
                    fail(r, ERR_NO_ANSWER);
                }
            }
            next = r->next;             // only now, there may be new ones
            if (r->aborted || r->state == DONE) end_request(r);
        }
    } while (more && net_micros() - start < POLL_TIME);
    polling = false;
}

nserror fetch_curl_register(void)
{
    static const struct fetcher_operation_table functions = {
        .initialise = http_initialise,
        .acceptable = http_acceptable,
        .setup      = http_setup,
        .start      = http_start,
        .abort      = http_abort,
        .free       = http_free,
        .poll       = http_poll,
        .finalise   = http_finalise,
    };
    nserror error = fetcher_add(lwc_string_ref(corestring_lwc_http), &functions);
    if (error == NSERROR_OK)
        error = fetcher_add(lwc_string_ref(corestring_lwc_https), &functions);
    return error;
}
