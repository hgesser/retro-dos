// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// surface.c: connects libnsfb, which draws for NetSurf, with the large screen, the mouse
// and the keyboard of Retro-DOS

#include <keyboard.h>
#include <netname.h>
#include <stdbool.h>
#include <stdlib.h>
#include <video.h>

#include "libnsfb.h"
#include "libnsfb_event.h"
#include "libnsfb_plot.h"
#include "libnsfb_plot_util.h"
#include "cursor.h"
#include "cp437.h"
#include "nsfb.h"
#include "plot.h"
#include "surface.h"
#include "keys.h"

// ---- Screen ----

static int set_geometry(nsfb_t *nsfb, int width, int height, enum nsfb_format_e format)
{
    (void)format;                       // there is only one
    struct screen_size size = { width, height };
    if (video_large(&size) != 0) return -1;
    uint8_t *image = realloc(nsfb->ptr, (size_t)size.width * size.height * 4);
    if (!image) return -1;
    nsfb->ptr = image;
    nsfb->width = size.width;
    nsfb->height = size.height;
    nsfb->linelen = size.width * 4;
    nsfb->format = NSFB_FMT_XRGB8888;
    select_plotters(nsfb);
    return 0;
}

static int initialise(nsfb_t *nsfb)
{
    return nsfb->ptr ? 0 : -1;
}

static int finalise(nsfb_t *nsfb)
{
    free(nsfb->ptr);
    nsfb->ptr = 0;
    video_graphics(0);
    return 0;
}

static void show(nsfb_t *nsfb, nsfb_bbox_t box)
{
    nsfb_bbox_t all = { 0, 0, nsfb->width, nsfb->height };
    if (!nsfb_plot_clip(&all, &box)) return;
    struct picture p = {
        (const uint32_t *)(void *)nsfb->ptr + (size_t)box.y0 * nsfb->width + box.x0,
        nsfb->width, box.x0, box.y0, box.x1 - box.x0, box.y1 - box.y0
    };
    video_picture(&p);
}

// Before NetSurf draws in the box the pointer disappears from there
static int claim(nsfb_t *nsfb, nsfb_bbox_t *box)
{
    struct nsfb_cursor_s *c = nsfb->cursor;
    if (c && c->plotted && nsfb_plot_bbox_intersect(box, &c->savloc))
        nsfb_cursor_clear(nsfb, c);
    return 0;
}

static int update(nsfb_t *nsfb, nsfb_bbox_t *box)
{
    struct nsfb_cursor_s *c = nsfb->cursor;
    if (c && !c->plotted && c->pixel) {
        nsfb_cursor_plot(nsfb, c);
        show(nsfb, c->savloc);
    }
    show(nsfb, *box);
    return 0;
}

static int cursor(nsfb_t *nsfb, struct nsfb_cursor_s *c)
{
    if (!c || !c->plotted) return true;
    nsfb_bbox_t before = c->savloc;
    nsfb_cursor_clear(nsfb, c);
    nsfb_cursor_plot(nsfb, c);
    show(nsfb, before);
    show(nsfb, c->savloc);
    return true;
}

// ---- Mouse and keyboard ----

#define EVENTS 32                       // more than one mouse event or key needs

static nsfb_event_t events[EVENTS];
static int          first, count;

static void put(enum nsfb_event_type_e type, int code)
{
    if (count == EVENTS) return;
    nsfb_event_t *e = &events[(first + count++) % EVENTS];
    e->type = type;
    e->value.keycode = code;
}

static void press(int code)
{
    put(NSFB_EVENT_KEY_DOWN, code);
    put(NSFB_EVENT_KEY_UP, code);
}

static void read_mouse(void)
{
    static const struct { uint32_t button; int code; } buttons[] = {
        { MOUSE_LEFT, NSFB_KEY_MOUSE_1 }, { MOUSE_MIDDLE, NSFB_KEY_MOUSE_2 },
        { MOUSE_RIGHT, NSFB_KEY_MOUSE_3 },
    };
    static uint32_t held;
    struct mouse_event m;
    while (count < EVENTS - 12 && mouse_read(&m) == 1) {
        if (m.x || m.y) {
            put(NSFB_EVENT_MOVE_RELATIVE, 0);
            nsfb_event_t *e = &events[(first + count - 1) % EVENTS];
            e->value.vector.x = m.x;
            e->value.vector.y = m.y;
            e->value.vector.z = 0;
        }
        for (int i = 0; i < 3; i++)
            if ((held ^ m.buttons) & buttons[i].button)
                put(m.buttons & buttons[i].button ? NSFB_EVENT_KEY_DOWN
                                                  : NSFB_EVENT_KEY_UP, buttons[i].code);
        held = m.buttons;
        // A fast turn counts for several steps, but not for too many
        int steps = abs(m.wheel) < 4 ? abs(m.wheel) : 4;
        while (steps-- > 0) press(m.wheel > 0 ? NSFB_KEY_MOUSE_4 : NSFB_KEY_MOUSE_5);
    }
}

// Keys without a character, by their scan code
static int special_key(int scan)
{
    static const struct { uint8_t scan, ctrl; int code; } keys[] = {
        { 0x48, 0x8D, NSFB_KEY_UP },     { 0x50, 0x91, NSFB_KEY_DOWN },
        { 0x4B, 0x73, NSFB_KEY_LEFT },   { 0x4D, 0x74, NSFB_KEY_RIGHT },
        { 0x47, 0x77, NSFB_KEY_HOME },   { 0x4F, 0x75, NSFB_KEY_END },
        { 0x49, 0x84, NSFB_KEY_PAGEUP }, { 0x51, 0x76, NSFB_KEY_PAGEDOWN },
        { 0x53, 0x93, NSFB_KEY_DELETE }, { 0x0F, 0x0F, NSFB_KEY_TAB },
    };
    for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++)
        if (keys[i].scan == scan || keys[i].ctrl == scan) return keys[i].code;
    return 0;
}

static void read_key(void)
{
    int modifiers = key_shift();
    unsigned key = key_read();
    int c = key & 0xFF, scan = key >> 8 & 0xFF, code;

    if (c == CTRL_KEY('q')) {
        put(NSFB_EVENT_CONTROL, 0);
        events[(first + count - 1) % EVENTS].value.controlcode = NSFB_CONTROL_QUIT;
        return;
    }
    if (netsurf_shortcut(c, scan, modifiers)) return;

    if (c == 0)                                             code = special_key(scan);
    else if (c == '\r' || c == '\n')                        code = NSFB_KEY_RETURN;
    else if (c == '\t' || c == '\b' || c == 0x1B)           code = c;
    else if (c < ' ')                                       code = 'a' + c - 1;
    else {
        // NetSurf does not have to know the layout of the keyboard for characters
        press(KEY_CHARACTER + cp437_to_unicode(c));
        return;
    }
    if (!code) return;
    if (c && c < ' ' && c != '\r' && c != '\t' && c != '\b' && c != 0x1B)
        modifiers = KEY_CTRL;
    if (modifiers & KEY_SHIFT) put(NSFB_EVENT_KEY_DOWN, NSFB_KEY_LSHIFT);
    if (modifiers & KEY_CTRL)  put(NSFB_EVENT_KEY_DOWN, NSFB_KEY_LCTRL);
    press(code);
    if (modifiers & KEY_CTRL)  put(NSFB_EVENT_KEY_UP, NSFB_KEY_LCTRL);
    if (modifiers & KEY_SHIFT) put(NSFB_EVENT_KEY_UP, NSFB_KEY_LSHIFT);
}

// timeout in milliseconds, -1 = wait as long as necessary
static bool input(nsfb_t *nsfb, nsfb_event_t *event, int timeout)
{
    (void)nsfb;
    uint64_t start = net_micros();
    for (;;) {
        if (count == 0) read_mouse();
        if (count == 0 && key_ready()) {
            read_key();
            // A shortcut may have changed something that has to be drawn
            if (count == 0) return false;
        }
        if (count > 0) {
            *event = events[first];
            first = (first + 1) % EVENTS;
            count--;
            return true;
        }
        if (timeout >= 0 && net_micros() - start >= timeout * 1000UL) return false;
    }
}

static int defaults(nsfb_t *nsfb)
{
    nsfb->format = NSFB_FMT_XRGB8888;
    select_plotters(nsfb);
    return 0;
}

static const nsfb_surface_rtns_t functions = {
    .defaults = defaults,
    .initialise = initialise,
    .finalise = finalise,
    .geometry = set_geometry,
    .input = input,
    .claim = claim,
    .update = update,
    .cursor = cursor,
};

// libnsfb has no number for other systems, that of Linux is not in use here
NSFB_SURFACE_DEF(retrodos, NSFB_SURFACE_LINUX, &functions)
