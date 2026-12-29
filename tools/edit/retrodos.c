/* ------------- retrodos.c ------------- */

/*
 * Screen, cursor and keyboard for Retro-DOS. Replaces console.c,
 * mouse.c and portab.c of FreeDOS EDIT, which talk to the PC BIOS.
 * AltConvert() and getkey() are taken from console.c.
 *
 * Distributed under the GNU General Public License, version 2, like the
 * rest of FreeDOS EDIT. See COPYING
 */

#include "dfpcomp.h"

unsigned video_mode = 3;		/* 80 columns, color */
unsigned video_page = 0;
int ui_update = 0;

/* ---------- video memory ---------- */

static BOOL valid(int offset)
{
    return offset >= 0 && offset < (int)sizeof screen;
}

u16 screen_peek(int offset)
{
    return valid(offset) ? screen[0][offset / 2] : 0;
}

void screen_poke(int offset, int c)
{
    if (valid(offset))
        screen[0][offset / 2] = c;
}

void movetoscreen(void *bf, int offset, int len)
{
    u16 *cells = bf;
    int i;
    for (i = 0; i < len / 2; i++)
        screen_poke(offset + 2 * i, cells[i]);
}

void movefromscreen(void *bf, int offset, int len)
{
    u16 *cells = bf;
    int i;
    for (i = 0; i < len / 2; i++)
        cells[i] = screen_peek(offset + 2 * i);
}

/* d: 1 = up, 0 = down */
void scroll_screen(RECT rc, int attr, int d)
{
    int x, y, n, step = d ? 1 : -1;
    int height = RectBottom(rc) - RectTop(rc) + 1;

    y = d ? RectTop(rc) : RectBottom(rc);
    for (n = 1; n <= height; n++, y += step)
        for (x = RectLeft(rc); x <= RectRight(rc); x++)
            PutVideoChar(x, y, n == height ? ' ' | attr << 8
                                           : GetVideoChar(x, y + step));
}

void clearscreen(void)
{
    int i;
    for (i = 0; i < SCREENWIDTH * SCREENHEIGHT; i++)
        screen_poke(2 * i, ' ' | 0x0700);
    cursor(0, 0);
}

void videomode(void)
{
}

BOOL isEGA(void) { return FALSE; }
BOOL isVGA(void) { return FALSE; }	/* so there is only one resolution */
void Set25(void) { }
void Set43(void) { }
void Set50(void) { }

/* ---------- cursor ---------- */

static struct cursor_state {
    int x, y;
    BOOL hidden;
} current, saved[MAXSAVES];
static int cs;

static void update_cursor(void)
{
    screen_cursor(current.x, current.y, !current.hidden);
}

void cursor(int x, int y)
{
    current.x = x;
    current.y = min(y, SCREENHEIGHT - 1);
    update_cursor();
}

void curr_cursor(int *x, int *y)
{
    *x = current.x;
    *y = current.y;
}

void savecursor(void)
{
    if (cs < MAXSAVES)
        saved[cs++] = current;
}

void restorecursor(void)
{
    if (cs) {
        current = saved[--cs];
        update_cursor();
    }
}

void SwapCursorStack(void)
{
    if (cs > 1) {
        struct cursor_state c = saved[cs-2];
        saved[cs-2] = saved[cs-1];
        saved[cs-1] = c;
    }
}

void hidecursor(void)
{
    current.hidden = TRUE;
    update_cursor();
}

void unhidecursor(void)
{
    current.hidden = FALSE;
    update_cursor();
}

void set_cursor_type(unsigned t)	/* there is only one shape */
{
    current.hidden = (t >> 8 & HIDECURSOR) != 0;
    update_cursor();
}

void normalcursor(void)
{
    set_cursor_type(0x0106);
}

/* ---------- keyboard ---------- */

BOOL keyhit(void)
{
    if (key_ready())
        return TRUE;
    screen_update();			/* nothing to do: time to show it */
    return FALSE;
}

unsigned Xbioskey(int cmd)
{
    if (cmd == KBSTAT)
        return keyhit();
    if (!key_ready())
        screen_update();
    return key_read();
}

/*
 * Shift state of the next key. A terminal does not tell when Shift is
 * released, so it stays until there is another key. Otherwise each
 * Shift+arrow would start to mark a new block
 */
unsigned getshift(void)
{
    static unsigned shift = 0;
    if (key_ready())
        shift = key_shift();
    return shift;
}

unsigned getkey(void)
{
    unsigned theShift;
    while (!keyhit())
        ;
    theShift = getshift();
    unsigned c = Xbioskey(READKB);
    unsigned theScan = c >> 8;
    c = c & 0xff;

    if ( theShift & (LEFTSHIFT|RIGHTSHIFT) ) {
        if (theScan == 0x52)
            return CTRL_V;		/* shift-ins is paste */
        if (theScan == 0x53)
            return CTRL_X;		/* shift-del is cut */
    }
    if ( (theShift & ALTKEY) && (theScan == 0x0e) )
        return CTRL_Z;			/* alt-backspace is undo */
    if ( (theShift & CTRLKEY) && (theScan == 0x92) )
        return CTRL_C;			/* ctrl-ins is copy */

    if (c != 0)
        return c;
    return (FKEY | theScan);
}

void beep(void)
{
}

static int altconvert[] = {
    ALT_A,ALT_B,ALT_C,ALT_D,ALT_E,ALT_F,ALT_G,ALT_H,
    ALT_I,ALT_J,ALT_K,ALT_L,ALT_M,ALT_N,ALT_O,ALT_P,
    ALT_Q,ALT_R,ALT_S,ALT_T,ALT_U,ALT_V,ALT_W,ALT_X,
    ALT_Y,ALT_Z,ALT_0,ALT_1,ALT_2,ALT_3,ALT_4,ALT_5,
    ALT_6,ALT_7,ALT_8,ALT_9
};

/* ------ convert an Alt+ key to its letter equivalent ----- */
int AltConvert(int c)
{
	int i, a = 0;
	for (i = 0; i < 36; i++)
		if (c == altconvert[i])
			break;
	if (i < 26)
		a = 'a' + i;
	else if (i < 36)
		a = '0' + i - 26;
	return a;
}

/* ---------- mouse: none ---------- */

void resetmouse(void) { }
BOOL mouse_installed(void) { return FALSE; }
int  mousebuttons(void) { return 0; }
void get_mouseposition(int *x, int *y) { *x = *y = -1; }
void set_mouseposition(int x, int y) { }
void show_mousecursor(void) { }
void hide_mousecursor(void) { }
void hide_mousecursor_in_rect(RECT rc) { }
int  button_releases(void) { return 0; }
void set_mousetravel(int minx, int maxx, int miny, int maxy) { }
