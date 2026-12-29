/* Changed for Retro-DOS in December 2026, see README.md */
/* --------- helpbox.h ----------- */

#ifndef HELPBOX_H
#define HELPBOX_H

/* --------- linked list of help text collections -------- */
struct helps {
    char *hname;
	char *comment;
    u32 hptr;
    u16 bit;
    u16 hheight;
    u16 hwidth;
	s16 nexthlp;	/* -1 = none */
	s16 prevhlp;
    void *hwnd;
	char *PrevName;
	char *NextName;
#ifdef FIXHELP
	struct helps *NextHelp;
#endif
};

#endif

