// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// expat.c: a small parser for XML, see expat.h. It knows elements, attributes,
// namespaces, CDATA and entities, also those a DOCTYPE defines. The text has to be UTF-8

#include <stdlib.h>
#include <string.h>

#include "expat.h"

#define MAX_DEPTH  200                  // elements inside each other
#define MAX_ATTRS  100                  // of one element, further ones are skipped
#define MAX_SPACES 64                   // namespaces at the same time
#define MAX_ENTITIES 64
#define MAX_OUTPUT 0x4000000            // 64 MB of text, against entities that multiply

struct text { char *s; size_t len, room; };

struct entity { const char *name, *value; size_t name_len, value_len; };

struct space { char *prefix, *uri; int depth; };

struct XML_ParserStruct {
    void                    *data;
    XML_StartElementHandler  start;
    XML_EndElementHandler    end;
    XML_CdataHandler         cdata_start, cdata_end;
    XML_CharacterDataHandler text;
    char                     separator;
    struct text              input;
    size_t                   output;
    struct entity            entities[MAX_ENTITIES];
    int                      entity_count;
    struct space             spaces[MAX_SPACES];
    int                      space_count;
    char                    *open[MAX_DEPTH];   // names of the open elements
    int                      depth;
};

// ---- Strings ----

static int append(struct text *t, const char *s, size_t len)
{
    if (t->room - t->len <= len) {
        size_t room = (t->len + len) * 2 + 64;
        char *bigger = realloc(t->s, room);
        if (!bigger) return -1;
        t->s = bigger;
        t->room = room;
    }
    if (len) memcpy(t->s + t->len, s, len);
    t->len += len;
    t->s[t->len] = 0;
    return 0;
}

static int append_character(struct text *t, unsigned long c)
{
    char s[4];
    if (c == 0 || c > 0x10FFFF || (c >= 0xD800 && c < 0xE000)) return -1;
    if (c < 0x80) {
        s[0] = c;
        return append(t, s, 1);
    }
    int more = c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
    s[0] = (0xFF00 >> (more + 1)) | c >> 6 * more;
    for (int i = 1; i <= more; i++) s[i] = 0x80 | (c >> 6 * (more - i) & 0x3F);
    return append(t, s, more + 1);
}

static int is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static const char *skip_spaces(const char *s)
{
    while (is_space(*s)) s++;
    return s;
}

// End of a name that starts at s
static const char *name_end(const char *s)
{
    while (*s && !is_space(*s) && !strchr("/>=<&\"'", *s)) s++;
    return s;
}

static char *copy(const char *s, size_t len)
{
    char *t = malloc(len + 1);
    if (!t) return 0;
    memcpy(t, s, len);
    t[len] = 0;
    return t;
}

// ---- Entities ----

static int add_reference(XML_Parser p, struct text *out, const char *s, size_t len)
{
    static const struct entity usual[] = {
        { "lt", "<", 2, 1 }, { "gt", ">", 2, 1 }, { "amp", "&", 3, 1 },
        { "quot", "\"", 4, 1 }, { "apos", "'", 4, 1 },
    };
    if (len > 1 && s[0] == '#') {
        unsigned long c = 0;
        int base = s[1] == 'x' ? 16 : 10;
        size_t i = base == 16 ? 2 : 1;
        if (i == len) return -1;
        for (; i < len; i++) {
            const char *digits = "0123456789abcdef";
            const char *d = strchr(digits, s[i] >= 'A' && s[i] <= 'F' ? s[i] + 32 : s[i]);
            if (!d || d - digits >= base || c > 0x10FFFF) return -1;
            c = c * base + (d - digits);
        }
        return append_character(out, c);
    }
    for (size_t i = 0; i < sizeof usual / sizeof *usual; i++)
        if (usual[i].name_len == len && memcmp(usual[i].name, s, len) == 0)
            return append(out, usual[i].value, 1);
    for (int i = 0; i < p->entity_count; i++) {
        const struct entity *e = &p->entities[i];
        if (e->name_len != len || memcmp(e->name, s, len) != 0) continue;
        p->output += e->value_len;              // not expanded again
        return p->output > MAX_OUTPUT ? -1 : append(out, e->value, e->value_len);
    }
    return 0;                                   // unknown, leave it out
}

// Text or value of an attribute with its entities replaced, 0 = error
static char *decode(XML_Parser p, const char *s, const char *end, int attribute)
{
    struct text out = { 0 };
    int error = append(&out, "", 0);
    while (s < end && !error) {
        const char *stop = s;
        while (stop < end && *stop != '&' && *stop != '\r' &&
               !(attribute && (*stop == '\n' || *stop == '\t'))) stop++;
        error = append(&out, s, stop - s);
        s = stop;
        if (s == end || error) break;
        if (*s == '&') {
            const char *last = memchr(s, ';', end - s);
            if (last) {
                error = add_reference(p, &out, s + 1, last - s - 1);
                s = last + 1;
            } else {
                error = append(&out, s++, 1);
            }
        } else if (attribute) {
            error = append(&out, " ", 1);
            s++;
        } else {                                // "\r\n" and "\r" count as "\n"
            error = append(&out, "\n", 1);
            s += s[1] == '\n' ? 2 : 1;
        }
    }
    if (!error) return out.s;
    free(out.s);
    return 0;
}

// s = after "<!DOCTYPE". Returns the place behind it, 0 = error
static const char *read_doctype(XML_Parser p, const char *s)
{
    int inside = 0;
    for (; *s; s++) {
        if (*s == '[') {
            inside = 1;
        } else if (*s == ']') {
            inside = 0;
        } else if (*s == '>' && !inside) {
            return s + 1;
        } else if (*s == '"' || *s == '\'') {
            s = strchr(s + 1, *s);
            if (!s) return 0;
        } else if (strncmp(s, "<!--", 4) == 0) {
            s = strstr(s + 4, "-->");
            if (!s) return 0;
            s += 2;
        } else if (strncmp(s, "<!ENTITY", 8) == 0 && is_space(s[8])) {
            const char *name = skip_spaces(s + 8), *stop = name_end(name);
            const char *value = skip_spaces(stop);
            if (*value != '"' && *value != '\'') {
                s = stop - 1;                   // in another file, or for the DOCTYPE
                continue;
            }
            const char *last = strchr(value + 1, *value);
            if (!last) return 0;
            if (p->entity_count < MAX_ENTITIES)
                p->entities[p->entity_count++] = (struct entity)
                    { name, value + 1, stop - name, last - value - 1 };
            s = last;
        }
    }
    return 0;
}

// ---- Namespaces ----

static int add_space(XML_Parser p, const char *prefix, const char *uri)
{
    if (p->space_count == MAX_SPACES) return -1;
    struct space *n = &p->spaces[p->space_count];
    n->prefix = copy(prefix, strlen(prefix));
    n->uri = copy(uri, strlen(uri));
    n->depth = p->depth;
    p->space_count++;
    return n->prefix && n->uri ? 0 : -1;
}

static void drop_spaces(XML_Parser p)
{
    while (p->space_count && p->spaces[p->space_count - 1].depth >= p->depth) {
        struct space *n = &p->spaces[--p->space_count];
        free(n->prefix);
        free(n->uri);
    }
}

// "prefix:name" as namespace, separator, name. The caller frees it
static char *full_name(XML_Parser p, const char *name, int attribute)
{
    const char *colon = strchr(name, ':'), *uri = 0;
    size_t len = colon ? colon - name : 0;
    if (colon || !attribute)                    // attributes have no default one
        for (int i = p->space_count - 1; i >= 0 && !uri; i--)
            if (strlen(p->spaces[i].prefix) == len &&
                memcmp(p->spaces[i].prefix, name, len) == 0) uri = p->spaces[i].uri;
    if (!uri || !*uri) return copy(name, strlen(name));
    struct text out = { 0 };
    if (append(&out, uri, strlen(uri)) || append(&out, &p->separator, 1) ||
        append(&out, colon ? colon + 1 : name, strlen(colon ? colon + 1 : name))) {
        free(out.s);
        return 0;
    }
    return out.s;
}

// ---- Elements ----

static int end_element(XML_Parser p)
{
    char *name = p->open[p->depth - 1];
    p->end(p->data, name);
    free(name);
    drop_spaces(p);
    p->depth--;
    return 0;
}

// s = after "<". Returns the place behind the element, 0 = error
static const char *start_element(XML_Parser p, const char *s)
{
    char *atts[2 * MAX_ATTRS + 1] = { 0 };
    int count = 0, error = 0, closed = 0;
    const char *stop = name_end(s);
    char *raw = stop > s && p->depth < MAX_DEPTH ? copy(s, stop - s) : 0;
    if (!raw) return 0;
    p->depth++;

    for (s = skip_spaces(stop); !error; s = skip_spaces(s)) {
        if (*s == '>') {
            s++;
            break;
        }
        if (s[0] == '/' && s[1] == '>') {
            s += 2;
            closed = 1;
            break;
        }
        stop = name_end(s);
        const char *value = skip_spaces(stop);
        error = -1;
        if (stop == s || *value != '=') break;
        value = skip_spaces(value + 1);
        if (*value != '"' && *value != '\'') break;
        const char *last = strchr(value + 1, *value);
        if (!last) break;
        char *name = copy(s, stop - s), *decoded = decode(p, value + 1, last, 1);
        s = last + 1;
        if (name && decoded) {
            error = 0;
            if (strcmp(name, "xmlns") == 0)
                error = add_space(p, "", decoded);
            else if (strncmp(name, "xmlns:", 6) == 0)
                error = add_space(p, name + 6, decoded);
            else if (count < MAX_ATTRS) {
                atts[2 * count] = name;
                atts[2 * count++ + 1] = decoded;
                continue;
            }
        }
        free(name);
        free(decoded);
    }
    // Only now all namespaces are known
    char *name = error ? 0 : full_name(p, raw, 0);
    if (!name) error = -1;
    for (int i = 0; i < count && !error; i++) {
        char *full = full_name(p, atts[2 * i], 1);
        if (!full) error = -1;
        free(atts[2 * i]);
        atts[2 * i] = full;
    }
    if (!error) p->start(p->data, name, (const char **)atts);
    free(name);
    for (int i = 0; i < 2 * count; i++) free(atts[i]);
    p->open[p->depth - 1] = raw;
    if (error) return 0;
    if (closed) end_element(p);
    return s;
}

static int parse(XML_Parser p, const char *s)
{
    int elements = 0;
    if (strncmp(s, "\xEF\xBB\xBF", 3) == 0) s += 3;
    while (*s) {
        if (*s != '<') {
            const char *stop = strchr(s, '<');
            if (!stop) stop = s + strlen(s);
            if (p->depth) {
                char *text = decode(p, s, stop, 0);
                if (!text) return -1;
                if (*text) p->text(p->data, text, strlen(text));
                free(text);
            }
            s = stop;
        } else if (strncmp(s, "<!--", 4) == 0) {
            s = strstr(s + 4, "-->");
            if (!s) return -1;
            s += 3;
        } else if (strncmp(s, "<![CDATA[", 9) == 0) {
            const char *stop = strstr(s + 9, "]]>");
            if (!stop || !p->depth) return -1;
            p->cdata_start(p->data);
            if (stop > s + 9) p->text(p->data, s + 9, stop - s - 9);
            p->cdata_end(p->data);
            s = stop + 3;
        } else if (strncmp(s, "<!DOCTYPE", 9) == 0) {
            s = read_doctype(p, s + 9);
        } else if (s[1] == '?') {
            s = strstr(s + 2, "?>");
            if (!s) return -1;
            s += 2;
        } else if (s[1] == '/') {
            const char *stop = name_end(s + 2);
            size_t len = stop - s - 2;
            if (!p->depth || strlen(p->open[p->depth - 1]) != len ||
                memcmp(p->open[p->depth - 1], s + 2, len) != 0) return -1;
            end_element(p);
            s = skip_spaces(stop);
            if (*s++ != '>') return -1;
        } else {
            if (!p->depth && elements++) return -1;     // only one outside
            s = start_element(p, s + 1);
        }
        if (!s) return -1;
    }
    return p->depth || !elements ? -1 : 0;
}

// ---- Interface ----

XML_Parser XML_ParserCreateNS(const char *encoding, char separator)
{
    (void)encoding;
    XML_Parser p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->separator = separator;
    if (add_space(p, "xml", "http://www.w3.org/XML/1998/namespace") == 0) return p;
    XML_ParserFree(p);
    return 0;
}

void XML_ParserFree(XML_Parser p)
{
    while (p->depth > 0) free(p->open[--p->depth]);
    p->depth = 0;
    drop_spaces(p);
    free(p->input.s);
    free(p);
}

void XML_SetUserData(XML_Parser p, void *data)
{
    p->data = data;
}

void XML_SetElementHandler(XML_Parser p, XML_StartElementHandler start,
                           XML_EndElementHandler end)
{
    p->start = start;
    p->end = end;
}

void XML_SetCdataSectionHandler(XML_Parser p, XML_CdataHandler start, XML_CdataHandler end)
{
    p->cdata_start = start;
    p->cdata_end = end;
}

void XML_SetCharacterDataHandler(XML_Parser p, XML_CharacterDataHandler text)
{
    p->text = text;
}

enum XML_Status XML_Parse(XML_Parser p, const char *s, int len, int last)
{
    if (len < 0 || append(&p->input, s, len) != 0) return XML_STATUS_ERROR;
    if (!last) return XML_STATUS_OK;
    return parse(p, p->input.s) == 0 ? XML_STATUS_OK : XML_STATUS_ERROR;
}
