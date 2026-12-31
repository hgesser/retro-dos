// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// plot.c: draws what NetSurf does not do on a frame buffer: the paths in SVG pictures,
// and pictures in another size without leaving out pixels. Text comes from font.c. framebuffer.c calls its table
// of functions usual_fb_plotters, see build.mk, and we put ours in front of it

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "libnsfb.h"
#include "libnsfb_plot.h"
#include "libnsfb_plot_util.h"

#include "utils/errors.h"
#include "netsurf/plotters.h"
#include "drawing.h"

struct bitmap;
extern const struct plotter_table usual_fb_plotters;
nsfb_t *framebuffer_set_surface(nsfb_t *surface);

struct plotter_table fb_plotters;

// ---- The surface ----

struct target {
    uint32_t   *pixels;
    int         stride;                 // in pixels
    nsfb_bbox_t clip;
    bool        rgb;                    // 0x00RRGGBB, otherwise 0x00BBGGRR
};

nsfb_t *drawing_surface(void)
{
    // There is no function that only asks for it
    nsfb_t *surface = framebuffer_set_surface(0);
    framebuffer_set_surface(surface);
    return surface;
}

static bool get_target(struct target *t)
{
    int width, height, linelen;
    enum nsfb_format_e format;
    uint8_t *pixels;
    nsfb_t *surface = drawing_surface();
    if (!surface) return false;
    nsfb_get_geometry(surface, &width, &height, &format);
    nsfb_get_buffer(surface, &pixels, &linelen);
    if (format == NSFB_FMT_XRGB8888 || format == NSFB_FMT_ARGB8888) t->rgb = true;
    else if (format == NSFB_FMT_XBGR8888 || format == NSFB_FMT_ABGR8888) t->rgb = false;
    else return false;
    nsfb_plot_get_clip(surface, &t->clip);
    nsfb_bbox_t all = { 0, 0, width, height };
    if (!nsfb_plot_clip(&all, &t->clip)) return false;
    t->pixels = (uint32_t *)(void *)pixels;
    t->stride = linelen / 4;
    return true;
}

// color = 0xBBGGRR and already multiplied by a, a = 0 to 255
static inline void blend(const struct target *t, uint32_t *p, uint32_t r, uint32_t g,
                         uint32_t b, uint32_t a)
{
    if (t->rgb) {
        uint32_t x = r;
        r = b;
        b = x;
    }
    if (a < 255) {
        uint32_t old = *p, rest = 255 - a;
        r += ((old & 255) * rest + 127) / 255;
        g += ((old >> 8 & 255) * rest + 127) / 255;
        b += ((old >> 16 & 255) * rest + 127) / 255;
    }
    *p = 0xFF000000 | (b > 255 ? 255 : b) << 16 | (g > 255 ? 255 : g) << 8 |
         (r > 255 ? 255 : r);
}

// ---- Paths ----

#define LINES 4                         // so many measurements per pixel from top to bottom

struct edge { float x0, y0, x1, y1; int direction; };       // y0 < y1

struct outline {
    struct edge *edges;
    int          count, room;
    bool         no_memory;
};

static float limit(float v)
{
    return v > -1e6f ? v < 1e6f ? v : 1e6f : -1e6f;         // also for NaN
}

static void add_edge(struct outline *o, float x0, float y0, float x1, float y1)
{
    if (y0 == y1 || o->no_memory) return;
    if (o->count == o->room) {
        int room = o->room ? 2 * o->room : 256;
        struct edge *bigger = realloc(o->edges, room * sizeof *bigger);
        if (!bigger) {
            o->no_memory = true;
            return;
        }
        o->edges = bigger;
        o->room = room;
    }
    o->edges[o->count++] = y0 < y1 ? (struct edge){ x0, y0, x1, y1, 1 }
                                   : (struct edge){ x1, y1, x0, y0, -1 };
}

struct crossing { float x; int direction; };

// Adds the part from x0 to x1 of one line to the coverage, 255 = a whole pixel
static void cover(float *line, int width, float x0, float x1)
{
    if (x0 < 0) x0 = 0;
    if (x1 > width) x1 = width;
    if (x1 <= x0) return;
    int first = x0, last = x1;
    const float whole = 255.0f / LINES;
    if (first == last) {
        line[first] += (x1 - x0) * whole;
        return;
    }
    line[first] += (first + 1 - x0) * whole;
    for (int i = first + 1; i < last; i++) line[i] += whole;
    if (last < width) line[last] += (x1 - last) * whole;
}

// Fills everything that is inside of the outline (rule "nonzero")
static void fill(const struct target *t, const struct outline *o, colour c)
{
    float top = 1e6f, bottom = -1e6f, left = 1e6f, right = -1e6f;
    for (int i = 0; i < o->count; i++) {
        const struct edge *e = &o->edges[i];
        if (e->y0 < top) top = e->y0;
        if (e->y1 > bottom) bottom = e->y1;
        if (e->x0 < left) left = e->x0;
        if (e->x1 < left) left = e->x1;
        if (e->x0 > right) right = e->x0;
        if (e->x1 > right) right = e->x1;
    }
    nsfb_bbox_t box = { floorf(left), floorf(top), ceilf(right), ceilf(bottom) };
    if (o->no_memory || !o->count || !nsfb_plot_clip(&t->clip, &box)) return;
    int width = box.x1 - box.x0;
    float *line = malloc((width + 1) * sizeof *line);
    struct crossing *crossings = malloc(o->count * sizeof *crossings);
    for (int y = box.y0; y < box.y1 && line && crossings; y++) {
        memset(line, 0, (width + 1) * sizeof *line);
        bool any = false;
        for (int part = 0; part < LINES; part++) {
            float at = y + (part + 0.5f) / LINES;
            int count = 0;
            for (int i = 0; i < o->count; i++) {
                const struct edge *e = &o->edges[i];
                if (at < e->y0 || at >= e->y1) continue;
                struct crossing n = {
                    e->x0 + (at - e->y0) * (e->x1 - e->x0) / (e->y1 - e->y0) - box.x0,
                    e->direction
                };
                int k = count++;                // sorted, there are only a few
                for (; k && crossings[k - 1].x > n.x; k--) crossings[k] = crossings[k - 1];
                crossings[k] = n;
            }
            for (int i = 0, inside = 0; i + 1 < count; i++) {
                inside += crossings[i].direction;
                if (inside) {
                    cover(line, width, crossings[i].x, crossings[i + 1].x);
                    any = true;
                }
            }
        }
        if (!any) continue;
        uint32_t *p = t->pixels + (size_t)y * t->stride + box.x0;
        for (int x = 0; x < width; x++) {
            uint32_t a = line[x] + 0.5f;
            if (a > 255) a = 255;
            if (a) blend(t, p + x, (c & 255) * a / 255, (c >> 8 & 255) * a / 255,
                         (c >> 16 & 255) * a / 255, a);
        }
    }
    free(line);
    free(crossings);
}

struct point { float x, y; };

// One polygon, always with the same sense of rotation, so that several unite
static void add_polygon(struct outline *o, const struct point *p, int count)
{
    float area = 0;
    for (int i = 0; i < count; i++) {
        const struct point *q = &p[(i + 1) % count];
        area += p[i].x * q->y - q->x * p[i].y;
    }
    for (int i = 0; i < count; i++) {
        const struct point *q = &p[(i + 1) % count];
        if (area > 0) add_edge(o, p[i].x, p[i].y, q->x, q->y);
        else add_edge(o, q->x, q->y, p[i].x, p[i].y);
    }
}

// A line with the width 2 * half, and a circle where it goes on from the one before
static void add_stroke(struct outline *o, struct point a, struct point b, float half,
                       bool joined)
{
    float dx = b.x - a.x, dy = b.y - a.y, length = sqrtf(dx * dx + dy * dy);
    if (length > 0) {
        dx *= half / length;
        dy *= half / length;
        struct point side[4] = { { a.x + dy, a.y - dx }, { b.x + dy, b.y - dx },
                                 { b.x - dy, b.y + dx }, { a.x - dy, a.y + dx } };
        add_polygon(o, side, 4);
    }
    if (joined && half > 0.7f) {
        struct point circle[24];
        int corners = half > 6 ? 24 : 12;
        for (int i = 0; i < corners; i++) {
            float angle = i * 6.2831853f / corners;
            circle[i] = (struct point){ a.x + half * cosf(angle), a.y + half * sinf(angle) };
        }
        add_polygon(o, circle, corners);
    }
}

struct pen {
    struct outline *fill, *stroke;      // 0 = not wanted
    float           half;
    struct point    start, at;
    bool            joined;             // there was a line before
};

static void line_to(struct pen *pen, struct point to)
{
    if (pen->fill) add_edge(pen->fill, pen->at.x, pen->at.y, to.x, to.y);
    if (pen->stroke) add_stroke(pen->stroke, pen->at, to, pen->half, pen->joined);
    pen->at = to;
    pen->joined = true;
}

static void curve_to(struct pen *pen, struct point b, struct point c, struct point d)
{
    struct point a = pen->at;
    float length = hypot(b.x - a.x, b.y - a.y) + hypot(c.x - b.x, c.y - b.y) +
                   hypot(d.x - c.x, d.y - c.y);
    int steps = 2 + (int)(sqrtf(length) * 1.2f);
    if (steps > 100) steps = 100;
    for (int i = 1; i <= steps; i++) {
        float s = (float)i / steps, r = 1 - s;
        float f0 = r * r * r, f1 = 3 * r * r * s, f2 = 3 * r * s * s, f3 = s * s * s;
        line_to(pen, (struct point){ f0 * a.x + f1 * b.x + f2 * c.x + f3 * d.x,
                                     f0 * a.y + f1 * b.y + f2 * c.y + f3 * d.y });
    }
}

static struct point transformed(const float *p, const float m[6])
{
    return (struct point){ limit(m[0] * p[0] + m[2] * p[1] + m[4]),
                           limit(m[1] * p[0] + m[3] * p[1] + m[5]) };
}

static nserror plot_path(const struct redraw_context *ctx, const plot_style_t *style,
                         const float *p, unsigned int n, const float m[6])
{
    struct target t;
    struct outline inside = { 0 }, line = { 0 };
    struct pen pen = { 0 };
    (void)ctx;
    if (!get_target(&t)) return NSERROR_OK;
    if (style->fill_type != PLOT_OP_TYPE_NONE && style->fill_colour != NS_TRANSPARENT)
        pen.fill = &inside;
    if (style->stroke_type != PLOT_OP_TYPE_NONE && style->stroke_colour != NS_TRANSPARENT)
        pen.stroke = &line;
    pen.half = plot_style_fixed_to_float(style->stroke_width) *
               sqrtf(fabsf(m[0] * m[3] - m[1] * m[2])) / 2;
    if (!(pen.half > 0.35f)) pen.half = 0.35f;              // still visible
    if (pen.half > 10000) pen.half = 10000;

    for (unsigned int i = 0; i < n; ) {
        int command = p[i++];
        unsigned int values = command == PLOTTER_PATH_BEZIER ? 6 :
                              command == PLOTTER_PATH_CLOSE ? 0 : 2;
        if (n - i < values) break;
        if (command == PLOTTER_PATH_MOVE || command == PLOTTER_PATH_CLOSE) {
            // For filling, every part of the path is closed
            if (pen.fill) add_edge(pen.fill, pen.at.x, pen.at.y, pen.start.x, pen.start.y);
            if (command == PLOTTER_PATH_CLOSE) {
                if (pen.stroke && pen.joined) {
                    add_stroke(pen.stroke, pen.at, pen.start, pen.half, true);
                    add_stroke(pen.stroke, pen.start, pen.start, pen.half, true);
                }
                pen.at = pen.start;
            } else {
                pen.start = pen.at = transformed(p + i, m);
            }
            pen.joined = false;
        } else if (command == PLOTTER_PATH_LINE) {
            line_to(&pen, transformed(p + i, m));
        } else if (command == PLOTTER_PATH_BEZIER) {
            curve_to(&pen, transformed(p + i, m), transformed(p + i + 2, m),
                     transformed(p + i + 4, m));
        } else {
            break;
        }
        i += values;
    }
    if (pen.fill) {
        add_edge(pen.fill, pen.at.x, pen.at.y, pen.start.x, pen.start.y);
        fill(&t, &inside, style->fill_colour);
    }
    if (pen.stroke) fill(&t, &line, style->stroke_colour);
    free(inside.edges);
    free(line.edges);
    return NSERROR_OK;
}

// ---- Pictures in another size ----

// Every pixel of the result is a sum of several source pixels, separately for x and y
#define WHOLE 4096                      // sum of the weights

struct part { int first, count, weights; };     // weights = index of the first one

struct parts { struct part *part; uint16_t *weights; };

static void free_parts(struct parts *p)
{
    free(p->part);
    free(p->weights);
}

// For the pixels from first to last, if size pixels become scaled ones
static bool make_parts(struct parts *p, int size, int scaled, int first, int last)
{
    double step = (double)size / scaled;
    int most = (int)step + 3, used = 0;
    p->part = malloc((last - first) * sizeof *p->part);
    p->weights = malloc((size_t)(last - first) * most * sizeof *p->weights);
    if (!p->part || !p->weights) return false;
    for (int i = first; i < last; i++) {
        // Smaller: the area this pixel covers. Larger: between the two closest pixels
        double from = i * step, to = from + step;
        if (step < 1) {
            from = (i + 0.5) * step - 0.5;
            to = from + 1;
        }
        int a = floor(from), b = ceil(to), best = 0, rest = WHOLE;
        struct part *q = &p->part[i - first];
        uint16_t *w = p->weights + used;
        if (b > a + most) b = a + most;
        *q = (struct part){ a < 0 ? 0 : a >= size ? size - 1 : a, 0, used };
        for (int k = a; k < b; k++) {
            double share = fmin(to, k + 1) - fmax(from, k);
            int weight = share > 0 ? (int)(share / (to - from) * WHOLE + 0.5) : 0;
            if (weight > rest) weight = rest;
            rest -= weight;
            int at = (k < 0 ? 0 : k >= size ? size - 1 : k) - q->first;
            if (at < q->count) {
                w[at] += weight;                // at the border
            } else {
                w[at] = weight;
                q->count = at + 1;
            }
            if (w[at] > w[best]) best = at;
        }
        w[best] += rest;
        used += q->count;
    }
    return true;
}

// One line of the source, narrower or wider. Four numbers per pixel, up to 255 * 16
static void scale_line(const uint32_t *from, const struct parts *x, int width, bool opaque,
                       uint16_t *to)
{
    for (int i = 0; i < width; i++, to += 4) {
        const struct part *q = &x->part[i];
        const uint16_t *w = x->weights + q->weights;
        const uint32_t *s = from + q->first;
        uint32_t r = 0, g = 0, b = 0, a = 0;
        for (int k = 0; k < q->count; k++) {
            uint32_t c = s[k], weight = w[k];
            if (!opaque) {
                uint32_t alpha = c >> 24;
                a += alpha * weight;
                if (alpha < 255) weight = (weight * alpha + 127) / 255;
            }
            r += (c & 255) * weight;
            g += (c >> 8 & 255) * weight;
            b += (c >> 16 & 255) * weight;
        }
        to[0] = r >> 8;
        to[1] = g >> 8;
        to[2] = b >> 8;
        to[3] = opaque ? 255 * 16 : a >> 8;
    }
}

struct image { const uint8_t *data; int width, height, linelen; bool opaque; };

static inline const uint32_t *image_line(const struct image *i, int number)
{
    return (const uint32_t *)(const void *)(i->data + (size_t)number * i->linelen);
}

static nserror plot_scaled(const struct target *t, const struct image *image, int x, int y,
                           int width, int height)
{
    nsfb_bbox_t box = { x, y, x + width, y + height };
    if (!nsfb_plot_clip(&t->clip, &box)) return NSERROR_OK;
    int columns = box.x1 - box.x0;
    struct parts px = { 0 }, py = { 0 };
    uint16_t *lines[2] = { malloc(columns * 8), malloc(columns * 8) };
    int       numbers[2] = { -1, -1 };          // which lines of the source these are
    uint32_t *sum = malloc(columns * 16);
    nserror   error = NSERROR_NOMEM;
    if (make_parts(&px, image->width, width, box.x0 - x, box.x1 - x) &&
        make_parts(&py, image->height, height, box.y0 - y, box.y1 - y) &&
        lines[0] && lines[1] && sum) {
        for (int row = box.y0; row < box.y1; row++) {
            const struct part *q = &py.part[row - box.y0];
            memset(sum, 0, columns * 16);
            for (int k = 0; k < q->count; k++) {
                uint32_t weight = py.weights[q->weights + k];
                int number = q->first + k, slot = number & 1;
                if (!weight) continue;
                if (numbers[slot] != number) {
                    scale_line(image_line(image, number), &px, columns, image->opaque,
                               lines[slot]);
                    numbers[slot] = number;
                }
                const uint16_t *line = lines[slot];
                for (int i = 0; i < 4 * columns; i++) sum[i] += line[i] * weight;
            }
            uint32_t *to = t->pixels + (size_t)row * t->stride + box.x0;
            const uint32_t half = WHOLE * 8;
            for (int i = 0; i < columns; i++) {
                const uint32_t *s = sum + 4 * i;
                uint32_t a = (s[3] + half) >> 16;
                if (a) blend(t, to + i, (s[0] + half) >> 16, (s[1] + half) >> 16,
                             (s[2] + half) >> 16, a);
            }
        }
        error = NSERROR_OK;
    }
    free_parts(&px);
    free_parts(&py);
    free(lines[0]);
    free(lines[1]);
    free(sum);
    return error;
}

// In the original size, repeated until the box is full. The first one is at x, y
static void plot_tiles(const struct target *t, const struct image *image, int x, int y,
                       const nsfb_bbox_t *box)
{
    int first = (box->x0 - x) % image->width;
    if (first < 0) first += image->width;
    for (int row = box->y0; row < box->y1; row++) {
        int number = (row - y) % image->height, column = first;
        const uint32_t *from = image_line(image, number < 0 ? number + image->height : number);
        uint32_t *to = t->pixels + (size_t)row * t->stride;
        for (int i = box->x0; i < box->x1; i++) {
            uint32_t c = from[column], a = image->opaque ? 255 : c >> 24;
            if (++column == image->width) column = 0;
            if (a == 255) blend(t, to + i, c & 255, c >> 8 & 255, c >> 16 & 255, 255);
            else if (a) blend(t, to + i, ((c & 255) * a + 127) / 255,
                              ((c >> 8 & 255) * a + 127) / 255,
                              ((c >> 16 & 255) * a + 127) / 255, a);
        }
    }
}

// libnsfb draws repeated pictures wrong if x is far to the left of the visible part, so
// we do that here, too
static nserror plot_bitmap(const struct redraw_context *ctx, struct bitmap *bitmap, int x,
                           int y, int width, int height, colour bg, bitmap_flags_t flags)
{
    nsfb_t *source = (nsfb_t *)bitmap;
    enum nsfb_format_e format;
    uint8_t *data;
    struct image image;
    struct target t;
    nsfb_get_geometry(source, &image.width, &image.height, &format);
    nsfb_get_buffer(source, &data, &image.linelen);
    image.data = data;
    image.opaque = format == NSFB_FMT_XBGR8888;
    if (width <= 0 || height <= 0 || image.width <= 0 || image.height <= 0)
        return NSERROR_OK;
    if (!get_target(&t))
        return usual_fb_plotters.bitmap(ctx, bitmap, x, y, width, height, bg, flags);

    nsfb_bbox_t box = { x, y, x + width, y + height };
    if (flags & BITMAPF_REPEAT_X) {
        box.x0 = t.clip.x0;
        box.x1 = t.clip.x1;
    }
    if (flags & BITMAPF_REPEAT_Y) {
        box.y0 = t.clip.y0;
        box.y1 = t.clip.y1;
    }
    if (!nsfb_plot_clip(&t.clip, &box)) return NSERROR_OK;
    if ((width == image.width && height == image.height) ||
        (image.width == 1 && image.height == 1)) {
        plot_tiles(&t, &image, x, y, &box);
        return NSERROR_OK;
    }
    if (flags & BITMAPF_REPEAT_X) x = box.x0 - ((box.x0 - x) % width + width) % width;
    if (flags & BITMAPF_REPEAT_Y) y = box.y0 - ((box.y0 - y) % height + height) % height;
    nserror error = NSERROR_OK;
    for (int row = y; row < box.y1 && !error; row += height)
        for (int column = x; column < box.x1 && !error; column += width)
            error = plot_scaled(&t, &image, column, row, width, height);
    return error;
}

__attribute__((constructor)) static void init(void)
{
    fb_plotters = usual_fb_plotters;
    fb_plotters.path = plot_path;
    fb_plotters.bitmap = plot_bitmap;
    fb_plotters.text = draw_text;
}
