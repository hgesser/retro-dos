/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/*
 * NCN - ein Norton-Commander-Ableger für DOS mit Zugriff auf Windows-Freigaben.
 *
 * Gemeinsame Deklarationen aller Module.
 *
 *   scr.c      Bildschirm (Puffer im Speicher, 25/43/50 Zeilen), Farben, Rahmen
 *   kbd.c      Tastatur (BIOS), Tastencodes
 *   ui.c       Dialoge, Eingabefelder, Meldungen, Menüleiste (F9)
 *   util.c     Pfade, Muster, Formate, Zeichenketten (ohne DOS, auch im Host-Test)
 *   dosname.c  DOS-Namen: 8.3-Prüfung und Kurznamen (ohne DOS, auch im Host-Test)
 *   codepage.c Zeichensätze: CP437/850 <-> UTF-8
 *   vfs.c      Dateisystem-Schicht; lokal (C:\...) und Dispatch
 *   vfat.c     lange Dateinamen auf FAT ohne Treiber (vfatfmt.c: das Format,
 *              ohne DOS, auch im Host-Test)
 *   vfs_smb.c  Windows-Freigaben //server/freigabe (libsmb2)
 *   vfs_ftp.c  FTP-Server ftp:// ftpes:// ftps:// (ftp.c: Protokoll, tls.c:
 *              Verschlüsselung mit mbedTLS, ftplist.c: Antworten und Listen
 *              lesen, ohne DOS, auch im Host-Test)
 *   panel.c    Dateipanels (Brief/Full/Wide/Info), Sortierung, Auswahl
 *   tree.c     Verzeichnisbaum: Tree-Panel, NCD tree (Alt-F10)
 *   fileops.c  Kopieren, Verschieben, Ordner, Löschen, Attribute
 *   viewer.c   F3: Betrachter (Text/Hex)
 *   hiew.c     HexView: Hex, Text, Disassembler, Ändern (exefmt.c: Programmformate,
 *              asm.c: Zeilen-Assembler, vfile.c: gepufferter Dateizugriff)
 *   editor.c   F4: Editor (CR/LF bleibt erhalten)
 *   net.c      Netzwerk: Einstellungen, Verbinden, Status
 *   config.c   NCN.INI
 *   lang.c     Sprache der Oberfläche (Deutsch/Englisch, Tabelle lang_en.txt)
 *   main.c     Hauptschleife, Befehlszeile, Menübefehle
 */
/* Für Retro-DOS geändert (Dezember 2026), siehe README.md */
#ifndef NCN_H
#define NCN_H

#include <stddef.h>
#include <stdio.h>
#include <time.h>

#include "lang.h"       /* Sprache der Oberfläche: tr(), snprintf übersetzt den Formatstring */

#define NCN_VERSION "0.8"
#define NCN_NAME "NCN"

/* ------------------------------------------------------------------ Bildschirm */

extern int scr_rows, scr_cols;
extern int scr_video;               /* 0 = Textmodus, sonst der Grafikmodus: 800, 1024 oder 1280 (Breite) */

/* Farben (Attribut-Byte: Hintergrund << 4 | Vordergrund) im Stil des NC */
enum
{
    C_PANEL = 0x1B,       /* hellcyan auf blau */
    C_PANEL_DIR = 0x1F,   /* weiß auf blau: Verzeichnisse */
    C_PANEL_SEL = 0x1E,   /* gelb auf blau: markierte Dateien */
    C_PANEL_CUR = 0x30,   /* schwarz auf cyan: Cursor */
    C_PANEL_CURSEL = 0x3E,/* gelb auf cyan */
    C_PANEL_HEAD = 0x1E,  /* Spaltenköpfe */
    C_PANEL_TITLE = 0x30, /* Pfad im aktiven Panel */
    C_MENU = 0x30,        /* Menüleiste und Menüs */
    C_MENU_HOT = 0x3E,
    C_MENU_SEL = 0x0F,    /* gewählter Menüeintrag */
    C_MENU_SELHOT = 0x0E,
    C_DLG = 0x70,         /* Dialoge: schwarz auf grau */
    C_DLG_HOT = 0x7E,
    C_DLG_INPUT = 0x30,
    C_DLG_BTN = 0x70,
    C_DLG_BTNSEL = 0x20,
    C_ERR = 0x4F,         /* Fehlermeldungen: weiß auf rot */
    C_ERR_BTNSEL = 0x70,
    C_KEYNUM = 0x07,      /* Funktionstastenleiste */
    C_KEYTXT = 0x30,
    C_CMDLINE = 0x07,
    C_VIEW = 0x1B,
    C_VIEW_BAR = 0x30,
    C_EDIT = 0x1E,
    C_EDIT_BLOCK = 0x30
};

void scr_init (void);
void scr_done (void);
void scr_set_lines (int lines);     /* Textmodus mit 25, 43 (EGA) oder 50 (VGA) Zeilen */
/* video 0: Textmodus mit lines Zeilen; sonst VESA-Grafik (gfx.c), und wenn
 * die Karte das nicht kann, ebenfalls der Textmodus */
void scr_set_mode (int lines, int video);
int scr_after_program (int lines);  /* nach einem DOS-Programm; 1 = Bildschirmgröße neu eingestellt */
/* Symbol vor einem Namen: belegt die Zellen (r, c) und (r, c + 1); nur im
 * Grafikmodus und wenn cfg.icons gesetzt ist, sonst geschieht nichts */
enum { ICON_DIR, ICON_FILE, ICON_ARCHIVE, ICON_PROGRAM, ICON_THUMB, ICON_COUNT };
void scr_icon (int r, int c, int id);
void scr_mark (int r, int c, int id);   /* dasselbe für ein Zeichen, das eine Zelle breit ist (ICON_THUMB) */
int scr_icon_width (void);          /* 2, wenn Symbole gezeigt werden, sonst 0 */
void scr_pointer_px (int x, int y); /* Mauspfeil im Grafikmodus, Bildpunkte */
void scr_put (int r, int c, int attr, int ch);
void scr_puts (int r, int c, int attr, const char *s);
void scr_putsn (int r, int c, int attr, const char *s, int width);   /* auffüllen/kürzen */
void scr_fill (int r, int c, int h, int w, int attr, int ch);
void scr_box (int r, int c, int h, int w, int attr, int dbl);
void scr_hline (int r, int c, int w, int attr, int dbl, int tees);
void scr_shadow (int r, int c, int h, int w);
void scr_cursor (int r, int c);      /* r < 0: Cursor aus */
void scr_flush (void);
void scr_pointer (int r, int c);     /* Mauszeiger auf diese Zelle; r < 0: keiner */
void scr_save (unsigned short **buf);           /* Ausschnitt sichern (ganzer Schirm) */
void scr_restore (unsigned short *buf);
void scr_show_user_screen (void);   /* DOS-Bildschirm zeigen (Strg-O) */
void scr_grab_user_screen (void);   /* DOS-Bildschirm merken (nach Programmstart) */
void scr_draw_user_screen (void);   /* DOS-Bildschirm in den Puffer (Panels aus) */

/* ------------------------------------------------------------------ Tastatur */

/* Normale Zeichen: 1..255. Sondertasten: K_EXT | Scancode, ggf. mit Umschaltbits. */
#define K_EXT 0x0100
#define K_SHIFTED 0x1000     /* Shift bei Bewegungstasten */
#define K_F(n) (K_EXT | (0x3A + (n)))          /* F1..F10 */
#define K_SF(n) (K_EXT | (0x53 + (n)))         /* Shift-F1..F10 */
#define K_CF(n) (K_EXT | (0x5D + (n)))         /* Strg-F1..F10 */
#define K_AF(n) (K_EXT | (0x67 + (n)))         /* Alt-F1..F10 */
enum
{
    K_ENTER = 13, K_ESC = 27, K_TAB = 9, K_BS = 8,
    K_UP = K_EXT | 0x48, K_DOWN = K_EXT | 0x50, K_LEFT = K_EXT | 0x4B, K_RIGHT = K_EXT | 0x4D,
    K_HOME = K_EXT | 0x47, K_END = K_EXT | 0x4F, K_PGUP = K_EXT | 0x49, K_PGDN = K_EXT | 0x51,
    K_INS = K_EXT | 0x52, K_DEL = K_EXT | 0x53,
    K_CLEFT = K_EXT | 0x73, K_CRIGHT = K_EXT | 0x74, K_CEND = K_EXT | 0x75,
    K_CPGDN = K_EXT | 0x76, K_CHOME = K_EXT | 0x77, K_CPGUP = K_EXT | 0x84,
    K_CINS = K_EXT | 0x92, K_CDEL = K_EXT | 0x93,
    K_STAB = K_EXT | 0x0F,
    K_F11 = K_EXT | 0x85, K_F12 = K_EXT | 0x86,
    K_GPLUS = 0x0200 | '+', K_GMINUS = 0x0200 | '-', K_GSTAR = 0x0200 | '*',
    K_CENTER = 10   /* Strg-Enter */
};
#define K_ALT(c) (0x0400 | (c))     /* Alt + Buchstabe/Ziffer (klein) */
#define K_CTRL(c) ((c) & 0x1F)      /* Strg + Buchstabe */

/* Maus (kbd.c): Ein Klick kommt als Taste K_MOUSE aus kbd_get(), die
 * Einzelheiten stehen dann in mouse; das Mausrad kommt als K_UP/K_DOWN. */
#define K_MOUSE 0x2000
enum { ME_DOWN = 1, ME_DBL, ME_DRAG };      /* gedrückt, Doppelklick, mit gedrückter Taste bewegt */
typedef struct
{
    int row, col;
    int button;                 /* 1 = links, 2 = rechts */
    int event;                  /* ME_* */
} mouse_ev;
extern mouse_ev mouse;
/* gfx.c: Ausgabe im VESA-Grafikmodus (16 Farben) */
int gfx_available (int video);
int gfx_enter (int video, int *rows, int *cols);
void gfx_leave (void);
void gfx_update (const unsigned short *buf, const unsigned char *icon, int cur_r, int cur_c);
void gfx_pointer (int x, int y);

void mouse_init (void);         /* Treiber suchen (INT 33h); nach jedem Wechsel der Bildschirmgröße neu */
void mouse_done (void);         /* aus, z. B. solange ein DOS-Programm läuft */
int mouse_poll (void);          /* 0 oder eine Taste (K_MOUSE, K_UP, K_DOWN) */

int kbd_get (void);                  /* wartet */
int kbd_hit (void);                  /* Taste da? */
int kbd_shift (void);                /* Umschaltstatus vom BIOS */
const char *kbd_name (int key);      /* für Fehlermeldungen/Tests */

/* ------------------------------------------------------------------ Dialoge */

int msg_box (const char *title, const char *text, const char *buttons, int error);
                                     /* buttons "&Ja|&Nein"; Rückgabe Index oder -1 */
void msg_info (const char *title, const char *fmt, ...);
void msg_error (const char *title, const char *fmt, ...);
void msg_status (const char *title, const char *text);   /* ohne Warten; nächster Neuaufbau löscht */
int input_box (const char *title, const char *prompt, char *buf, int size, int password);
                                     /* 1 = OK */

void text_box (const char *title, const char *text);   /* Text zum Lesen, mit Blättern */
int list_box (const char *title, const char *const *items, int n, int sel);
                                     /* Auswahlliste, "-" = Trennlinie; Index oder -1 */

/* Formulare: Liste von Feldern, Navigation mit Tab, OK/Abbruch */
enum { F_LABEL, F_INPUT, F_PASSWORD, F_CHECK, F_RADIO, F_BUTTON, F_TEXT };
                           /* F_TEXT: Beschriftung ohne '&'-Kurztaste (fuer Dateinamen) */
typedef struct
{
    int type;
    int row, col;          /* relativ zum Dialoginneren */
    const char *text;      /* Beschriftung */
    char *buf;             /* F_INPUT/F_PASSWORD */
    int size;              /* Puffergröße bzw. Feldbreite */
    int *value;            /* F_CHECK: 0/1; F_RADIO: gewählter Wert */
    int radio_value;       /* F_RADIO: Wert dieses Knopfs */
    int width;             /* Eingabefeldbreite */
} form_field;
int form_run (const char *title, int h, int w, form_field *f, int n, int error);
                           /* Rückgabe: Index des gedrückten Knopfes, -1 bei Esc */
int form_run_focus (const char *title, int h, int w, form_field *f, int n, int error, int focus);

/* Fortschrittsanzeige für längere Vorgänge */
void progress_open (const char *title);
int progress_update (const char *line1, const char *line2, long long done, long long total);
                           /* 1 = Abbruch gewünscht (Esc) */
void progress_close (void);

/* ------------------------------------------------------------------ Menüleiste */

int menu_run (int start_menu);       /* liefert Befehls-ID oder 0 */
void menu_draw_idle (void);          /* Menüleiste ohne Auswahl, rechts die Uhr (cfg.menubar) */
int menu_at (int col);               /* Menü, dessen Titel in der obersten Zeile an dieser Spalte steht; -1 */

/* Befehle (Menü und Tasten) */
enum
{
    CMD_NONE = 0,
    /* Left/Right */
    CMD_BRIEF, CMD_FULL, CMD_WIDE, CMD_INFO, CMD_TREE, CMD_QUICKVIEW, CMD_COMPRESSED,
    CMD_FINDPANEL, CMD_DIRINFO, CMD_ONOFF,
    CMD_SORT_NAME, CMD_SORT_EXT, CMD_SORT_TIME, CMD_SORT_SIZE, CMD_SORT_UNSORTED,
    CMD_REREAD, CMD_FILTER, CMD_DRIVE,
    /* Files */
    CMD_HELP, CMD_USERMENU, CMD_VIEW, CMD_EDIT, CMD_COPY, CMD_MOVE, CMD_MKDIR, CMD_DELETE,
    CMD_PACK, CMD_ATTRIB, CMD_SELECT, CMD_DESELECT, CMD_INVERT, CMD_RESTORE, CMD_QUIT,
    /* Disk */
    CMD_DISKCOPY, CMD_FORMAT, CMD_LABEL, CMD_NETWORK,
    /* Commands */
    CMD_NCD, CMD_FIND, CMD_HISTORY, CMD_EGALINES, CMD_SYSINFO, CMD_SWAP, CMD_PANELS,
    CMD_COMPARE, CMD_MENUEDIT, CMD_EXTEDIT, CMD_EDITORS, CMD_CONFIG,
    /* Netz */
    CMD_NETCONNECT, CMD_NETDISCONNECT, CMD_NETSETTINGS, CMD_NETSTATUS,
    CMD_TOOL_BASE = 1000   /* + Index in TOOLS.MNU */
};
#define CMD_RIGHT 0x8000   /* Bit: Befehl betrifft das rechte Panel (Left/Right-Menü) */

/* ------------------------------------------------------------------ Dateisystem */

#define NCN_PATH 512
#define NCN_NAMELEN 256

/* DOS-Attribute */
enum { A_RDONLY = 0x01, A_HIDDEN = 0x02, A_SYSTEM = 0x04, A_DIR = 0x10, A_ARCH = 0x20 };

typedef struct
{
    char name[NCN_NAMELEN];   /* Anzeigename (Bildschirm-Codepage) */
    unsigned long long size;
    time_t mtime;
    unsigned attr;
    unsigned char marked;
} fentry;

typedef struct vfs_ops
{
    const char *name;
    int (*list) (const char *dir, fentry **out, int *n);
    int (*stat) (const char *path, fentry *fe);
    void *(*open) (const char *path, int write);  /* write: 0 lesen, 1 neu/überschreiben */
    long (*read) (void *h, void *buf, long n);
    long (*write) (void *h, const void *buf, long n);
    long long (*seek) (void *h, long long off);
    long long (*size) (void *h);
    int (*close) (void *h);
    int (*mkdir) (const char *path);
    int (*rmdir) (const char *path);
    int (*unlink) (const char *path);
    int (*rename) (const char *from, const char *to);
    int (*setattr) (const char *path, unsigned attr);
    int (*settime) (const char *path, time_t t);
    int (*freespace) (const char *path, unsigned long long *free, unsigned long long *total);
    int (*setmeta) (const char *path, int is_dir, int set_attr, unsigned attr, time_t t);
                           /* Attribute und Zeit in einem Schritt; t == 0: Zeit bleibt */
} vfs_ops;

extern vfs_ops vfs_local, vfs_smb, vfs_ftp, vfs_arc;
vfs_ops *vfs_for (const char *path);
int vfs_is_arc (const char *path);      /* im Archiv: C:\X.ZIP::\ordner (vfs_arc.c) */
int vfs_outside_dos (const char *path); /* Netz oder Archiv: DOS-Programme sehen den Pfad nicht */
int arc_name_known (const char *name);  /* .zip, .7z, .rar ...: Enter oeffnet es als Ordner */
void vfs_arc_forget (void);             /* Archive schliessen, in denen kein Panel steht */
int vfs_is_net (const char *path);      /* //server... oder ftp://server... */
int vfs_is_ftp (const char *path);      /* ftp://, ftpes://, ftps:// */
int vfs_ftp_scheme (const char *path);  /* Länge von "ftp://" usw., sonst 0 */
int vfs_is_share_list (const char *path);   /* //server: Liste der Freigaben */
int vfs_same_file (const char *a, const char *b);   /* dieselbe Datei, auch ueber andere Schreibweise? */
int vfs_local_lfn (const char *path);  /* 1 = das Laufwerk kann lange Dateinamen */
int vfs_dos_path (const char *path, char *out);    /* lokaler Pfad, wie DOS-Programme ihn kennen
                                                    * (kurze Namen); out: NCN_PATH; 0 = ok */
int lfn_selftest (const char *drive, int keep);  /* lfntest.c: NCN /LFNTEST A: */
int ftp_selftest (int argc, char **argv);        /* ftptest.c: NCN /FTPTEST server ... */
const char *vfs_lfn_mode (const char *path);   /* kurzer Text für das Info-Panel */
void vfs_long_path (char *path);       /* umgekehrt: kurzer DOS-Pfad -> Pfad mit langen Namen */
void vfs_local_changed (void);         /* ein fremdes Programm hat auf den Laufwerken gearbeitet */
const char *vfs_local_note (void);     /* Hinweis nach einer Operation ("" = keiner), z. B. dass
                                        * ein langer Name nicht eingetragen werden konnte */
const char *vfs_error (void);          /* Text zum letzten Fehler */
const char *errno_text (int e);         /* errno als deutscher Text */
int drive_exists (int d);               /* 1 = A: */
int getcwd_drive (int d, char *buf, int size);
void vfs_set_error (const char *fmt, ...);

/* Pfade (util.c). Alle Pfadpuffer sind NCN_PATH Bytes groß. */
#define PATH_INVALID "~PFAD~ZU~LANG~"   /* Ergebnis von path_join bei Überlauf */
int path_join (char *out, const char *dir, const char *name);
                                        /* -1: zu lang, out = PATH_INVALID (kein
                                         * Dateisystem nimmt das an; nie kürzen!) */
int path_parent (char *path, char *child_out);   /* 0 = schon Wurzel */
int path_is_root (const char *path);
int path_is_abs (const char *path);     /* "X:\..." oder "//server..." */
const char *path_base (const char *path);
void path_normalize (char *path);       /* lokal: C:\..., Netz: //server/freigabe/... */
int dos_device_name (const char *name); /* CON, NUL, COM1 ...: unter DOS ein Gerät */

/* Zeitzonen zum Auswählen (Netzwerk-Einstellungen); tz im Format der Variablen TZ */
typedef struct
{
    const char *name;           /* für Menschen, z. B. "Mitteleuropa: ..." */
    const char *tz;             /* z. B. "CET-1CEST,M3.5.0,M10.5.0/3" */
} tz_zone;
extern const tz_zone tz_zones[];
extern const int tz_zone_count;
int tz_find (const char *tz);           /* Index oder -1 (eigene Angabe) */
int dos_valid_83 (const char *name);    /* dosname.c: passt unveraendert ins 8.3-Schema */
void dos_83_alias (const char *name, int n, char out[13]);   /* "RECHNU~1.PDF", n ab 1 */

/* Netzwerk/SMB */
int smb_ensure_network (void);          /* 0 = Netz läuft */
const char *smb_my_ip (void);
void smb_forget_all (void);
void smb_take_credentials (char *path);  /* //user:pw@server/... -> //server/... */
void smb_hide_password (char *text, size_t size);   /* Kennwort in "//user:pw@server" -> *** */
int smb_connection_list (char *buf, int size);      /* "//server/freigabe" je Zeile */
int smb_connection_info (char *buf, int size);      /* mit Benutzer, SMB-Version, Signing */
void smb_disconnect (const char *server_share);
int smb_same_file (const char *a, const char *b);   /* fuer vfs_same_file */

/* Für FTP aus vfs_smb.c: Namen auflösen wie bei Freigaben (Zwischenspeicher,
 * NetBIOS, DNS, Esc), Adresse merken; Esc gedrückt? */
int net_server_lookup (const char *name, char *addr, size_t size);
void net_server_pin (const char *name, const char *addr);
int net_abort_key (void);
void smbnet_entropy_add (const void *data, size_t len);
void smbnet_seedfile (const char *path);  /* NCN.RND: Zufall über die Sitzungen sammeln */

/* FTP (vfs_ftp.c) */
void ftp_take_credentials (char *path);  /* ftp://user:pw@... -> ftp://user@..., einheitliche Form */
int ftp_same_file (const char *a, const char *b);
int ftp_same_site (const char *a, const char *b);
void ftp_set_login (const char *url, const char *user, const char *pass, int plain);
int ftp_start_path (const char *url, char *out);    /* ftp://server -> ftp://server/startordner */
int ftp_mode_of (const char *path);     /* Unix-Rechte, -1 = unbekannt */
int ftp_tls_estimate (void);            /* Sekunden für einen TLS-Aufbau auf diesem PC, höchstens */
int ftp_use_tls12 (void);               /* gilt "höchstens TLS 1.2" (Einstellung oder Automatik)? */
int ftp_chmod (const char *path, int mode);
int ftp_connection_list (char *buf, int size);   /* "ftp://benutzer@server" je Zeile */
int ftp_connection_info (char *buf, int size);
void ftp_disconnect (const char *key);
void ftp_forget_all (void);

/* ------------------------------------------------------------------ Panels */

enum { PM_BRIEF, PM_FULL, PM_WIDE, PM_INFO, PM_TREE, PM_QUICK };
enum { PS_NAME, PS_EXT, PS_TIME, PS_SIZE, PS_UNSORTED };

typedef struct
{
    char path[NCN_PATH];
    fentry *e;
    int n;
    int cur, top;
    int mode, sort, on;
    int left, width;         /* Bildschirmspalte, Breite */
    char filter[64];
    int nmarked;
    unsigned long long msize;
    int sel_saved_n;         /* Re-store selection */
    char **sel_saved;
} panel;

extern panel pnl[2];
extern int active;          /* 0 links, 1 rechts */
extern int panels_visible;

void panel_init (panel *p, const char *path);
int panel_read (panel *p, const char *keep_name);
void panel_draw (panel *p, int is_active);
void panel_layout (void);
int panel_key (panel *p, int key);    /* 1 = verarbeitet */
fentry *panel_current (panel *p);
void panel_select_pattern (panel *p, const char *pattern, int select);
void panel_invert (panel *p);
int panel_chdir (panel *p, const char *path);
int panel_go (panel *p, const char *path);  /* wie panel_chdir; ftp://server -> Startordner */
int panel_enter_archive (panel *p, const fentry *e);    /* Datei e als Archiv betreten */
void panel_sort (panel *p);
int wildmatch (const char *pattern, const char *name);
int wildmatch_list (const char *list, const char *name);   /* "*.exe;*.com" */
void panel_save_selection (panel *p);
void panel_restore_selection (panel *p);
int panel_find_prefix (panel *p, const char *prefix, int from);
int panel_top_row (void);
int panel_height (void);
int panel_usable (panel *p);         /* sichtbar, eingeschaltet und eine Dateiliste */
int panel_contains (const panel *p, int row, int col);  /* liegt die Bildschirmzelle im Panel? */
int panel_mouse (panel *p);          /* Klick (mouse) im Panel: 1 = verarbeitet, 2 = Doppelklick auf
                                      * den Eintrag unter dem Cursor (wie Enter) */
void panel_invalidate_cache (void);  /* Quick view/Info neu ermitteln (nach Dateioperationen) */

/* Verzeichnisbaum (tree.c): Tree-Panel und NCD tree */
void tree_root_of (const char *path, char *root);   /* "C:\", "//server/freigabe", "X.ZIP::" */
void tree_invalidate (void);         /* Ordner angelegt/gelöscht/umbenannt: Bäume neu lesen */
void tree_sync (void);               /* vor dem Bildaufbau: Baum und Datei-Panel abgleichen */
extern int tree_busy;                /* ein Dateibefehl arbeitet im Tree-Panel: nicht abgleichen */
void tree_panel_draw (panel *p, int is_active);
int tree_panel_key (panel *p, int key);
int tree_panel_find (panel *p, const char *prefix, int from);
void tree_panel_click (panel *p, int row);   /* Mausklick auf eine Zeile des Baums */
int ncd_tree (char *path);           /* Alt-F10; 1 = path ist der gewählte Ordner */

/* ------------------------------------------------------------------ Funktionen */

void op_copy_move (int move);
void op_mkdir (void);
void op_delete (void);
void op_attrib (void);
void op_pack (void);          /* Alt-F5: Auswahl in ein ZIP-Archiv packen */
void op_find (void);
void view_file (const char *path, int hexview);   /* hexview: gleich in die HexView */
void edit_file (const char *path);
long long hiew_view (const char *path, int start_edit, long long start, int start_hex, int *f10);
        /* HexView (Hex/Disassembler/Bearbeiten). start: Dateiposition, -1 = Einsprungpunkt
         * im Disassembler. Rückgabe: letzte Cursorposition; *f10 = 1 wenn mit F10 beendet */
int is_program_file (const char *name);
void net_utilities (void);
void net_settings (void);
int drive_menu (int which);          /* Laufwerk/Freigabe wählen, 1 = gewechselt */
void sysinfo_show (void);
void config_dialog (void);

/* ------------------------------------------------------------------ Konfiguration */

typedef struct
{
    /* Netzwerk */
    char ip[32], netmask[32], gateway[32], dns[32];
    char domain[64], user[64];
    int sign;                 /* Signing verlangen */
    int netbios;              /* kurze Servernamen über NetBIOS auflösen (WINS, Rundruf) */
    char wins[32];            /* WINS-Server, leer = nur Rundruf */
    int version;              /* 0 any, 1 2.1, 2 3.0, 3 3.1.1 */
    char timezone[64];
    char recent[8][128];      /* zuletzt benutzt: //server/freigabe, ftp://benutzer@server */
    int ftp_tls;              /* ftp://: 1 = TLS, wenn der Server es kann; 0 = ohne */
    int ftp_active;           /* FTP-Datenverbindung aktiv (PORT) statt passiv */
    int ftp_tls12;            /* FTP über TLS: 0 automatisch (höchstens TLS 1.2, wenn der PC
                               * langsam ist), 1 immer höchstens 1.2, 2 immer auch 1.3 */
    /* Anzeige */
    int lines;                /* 25/43/50 */
    int video;                /* VESA-Grafik: 0 aus, 800, 1024 oder 1280 (Breite in Bildpunkten) */
    int icons;                /* im Grafikmodus Symbole vor den Namen */
    int menubar;              /* Menüleiste mit Uhr immer zeigen, nicht nur mit F9 */
    int show_hidden;
    int lowercase;            /* Dateinamen klein anzeigen (wie NC) */
    int auto_hexview;         /* Programme mit F3/F4 direkt in der HexView öffnen */
    int lfn;                  /* lange Namen auf FAT selbst lesen/schreiben: 0 aus, 1 ab DOS 7, 2 immer */
    int mouse;                /* Maus benutzen, wenn ein Treiber geladen ist */
    char language[8];         /* Sprache: "de", "en"; leer = nach dem Land von DOS */
    /* Bestätigungen */
    int confirm_delete, confirm_overwrite, confirm_quit;
    /* Editoren */
    char ext_editor[128];     /* leer = eingebaut */
    char ext_viewer[128];
    /* Panels */
    char left_path[NCN_PATH], right_path[NCN_PATH];
    int left_mode, right_mode, left_sort, right_sort;
} ncn_config;

extern ncn_config cfg;
extern char ncn_dir[NCN_PATH];       /* Programmverzeichnis */
void config_load (void);
void config_save (void);
void config_add_recent (const char *share);

/* ------------------------------------------------------------------ Hilfen */

unsigned long ncn_free_memory (void);
int run_command (const char *cmd, int wait_key);   /* DOS-Befehl ausführen (main.c) */
int copy_to_temp (const char *src, char *local, size_t size);   /* Netzdatei lokal holen */
void redraw_all (void);
char *xstrdup (const char *s);
void *xmalloc (size_t n);
void *xrealloc (void *old, size_t n);
void fmt_size (char *out, unsigned long long n, int width);   /* 1.234.567 bzw. 12M */
void fmt_date (char *out, time_t t);   /* 08.11.26 */
void fmt_time (char *out, time_t t);   /* 15:47 */
int str_icmp (const char *a, const char *b);
int str_nicmp (const char *a, const char *b, size_t n);
void str_lower (char *s);
void str_upper (char *s);
#define read_line ncn_read_line       /* Retro-DOS: bdos.h kennt den Namen schon */
int read_line (FILE *f, char *buf, int size);   /* 1 Zeile, 0 Ende, -1 zu lang (verworfen) */

#endif
