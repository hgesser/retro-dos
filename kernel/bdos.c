// Retro-DOS
// bdos.c

#include "bios.h"
#include "bdos.h"
#include "path.h"
#include "file.h"
#include "clock.h"
#include "drives.h"
#include "memory.h"
#include "timer.h"

static void copy_str(char *dst, const char *src)
{
    while ((*dst++ = *src++))
        ;
}

// Zählung der Funktionen 36h und 47h: 0 = aktuelles, 1 = A:, ...
static int drive_number(uint64_t drive)
{
    return drive == 0 ? get_current_drive() : (int)drive - 1;
}

static uint64_t drive_info(uint64_t drive, struct drive_info *d)
{
    struct volume *v = get_drive(drive_number(drive));
    if (!v) return (uint64_t)-2;

    uint64_t bytes = v->cluster_size * 512;     // pro Cluster
    fat_label(v, d->label);
    d->total = v->cluster_count * bytes;
    d->free  = fat_free(v) * bytes;
    return 0;
}

static uint64_t find_next(struct find_data *d)
{
    struct dir_pos p = { d->cluster, d->index };
    struct fat_entry f;

    // Seit dem letzten Aufruf kann der Datenträger entfernt worden sein
    const struct volume *v = find_volume(d->mount);
    if (!v) return (uint64_t)-1;
    while (fat_next(v, &p, &f)) {
        // Den kurzen Namen zeigt dir nicht an, er zählt darum nur, wenn
        // er genau dasteht. Sonst träfe "del *1.txt" auch "NAME~1.TXT"
        if (!match_name(d->pattern, f.name)
            && !same_name(d->pattern, f.short_name))
            continue;
        d->cluster = p.cluster;
        d->index   = p.index;
        copy_str(d->name, f.name);
        copy_str(d->short_name, f.short_name);
        d->attr = f.attr;
        d->date = f.date;
        d->time = f.time;
        d->size = f.size;
        return 0;
    }
    d->cluster = 0;                 // auch weitere Aufrufe finden nichts
    return (uint64_t)-1;
}

static uint64_t find_first(const char *pattern, struct find_data *d)
{
    struct location l;
    const char *last;                   // Muster hinter dem Pfad

    d->cluster = 0;
    int r = path_walk(pattern, &l, &last);
    if (r != 0) return (uint64_t)r;

    unsigned n = 0;
    while (last[n]) n++;
    if (n >= sizeof d->pattern) return (uint64_t)-1;
    copy_str(d->pattern, last);
    d->mount = l.volume->mount;

    struct dir_pos p;
    fat_first(l.dir, &p);
    d->cluster = p.cluster;
    d->index   = p.index;
    return find_next(d);
}

// Attribute einer Datei oder eines Verzeichnisses
static uint64_t get_attr(const char *path)
{
    struct location l;
    struct fat_entry f;
    int r = path_find(path, &l, &f);
    return r == 0 ? f.attr : (uint64_t)r;
}

// immer auf die Konsole, auch bei umgeleiteter Ausgabe
static void print_str(const char *s)
{
    while (*s)
        bios.conout(*s++);
}

// Ausgabe des Programms, geht an Handle 1
static void put_str(const char *s)
{
    uint64_t n = 0;
    while (s[n]) n++;
    file_write(HANDLE_OUT, s, n);
}

static void put_char(char c)
{
    file_write(HANDLE_OUT, &c, 1);
}

// Vorausgetippte Zeichen. Wir holen sie auch zwischendurch ab, denn
// nur so fällt Strg-C auf, während ein Programm rechnet und ausgibt
static char     keys[64];
static unsigned key_first = 0, key_count = 0;
static int      break_seen = 0;

// Auf die nächste Taste zu warten ist der richtige Moment, um nach neuen
// Datenträgern zu sehen: Kein Befehl ist mittendrin. Kurz nach einer Taste
// noch nicht, damit das Tippen nicht stockt
#define CHECK_INTERVAL 1000000          // Mikrosekunden
static uint64_t last_check = 0;

static void check_devices(void)
{
    print_later(1);
    bios.poll_devices();
    drives_update();
    print_later(0);
    last_check = micros();
}

static void idle(void)
{
    if (micros() - last_check >= CHECK_INTERVAL) check_devices();
}

static void poll_keys(void)
{
    while (key_count < sizeof keys && bios.conready()) {
        char c = bios.conin();
        last_check = micros();
        if (c == CTRL_C) {
            key_count = 0;              // auch Vorausgetipptes verwerfen
            break_seen = 1;
        } else {
            keys[(key_first + key_count++) % sizeof keys] = c;
        }
    }
}

// Programm beenden, wenn Strg-C gedrückt wurde. COMMAND.COM fragt
// stattdessen selbst nach, siehe 33h
static void check_break(void)
{
    poll_keys();
    if (break_seen && !*exec_handles_break()) {
        print_str("^C\r\n");
        exit_user(EXIT_BREAK);
    }
}

int key_or_message(void)
{
    for (;;) {
        check_break();
        if (key_count > 0 || break_seen) return 1;
        if (print_waiting()) return 0;
        idle();
    }
}

char read_key(void)
{
    check_break();
    while (key_count == 0 && !break_seen) {
        idle();
        check_break();
    }
    if (break_seen) return CTRL_C;
    char c = keys[key_first];
    key_first = (key_first + 1) % sizeof keys;
    key_count--;
    return c;
}

// Nächstes Zeichen einer ESC-Folge. Sie kommt in einem Stück, nach einer
// kurzen Pause war es also die Taste Esc: 0
char next_sequence_key(void)
{
    uint64_t start = micros();
    do {
        poll_keys();
        if (key_count > 0) return read_key();
    } while (micros() - start < 50000 && !break_seen);
    return 0;
}

// Zeichen von Handle 0, am Ende einer Datei Strg-Z
static char input_char(int echo)
{
    char c;
    if (file_is_console(HANDLE_IN)) {
        c = read_key();
        if (echo && c != CTRL_C) bios.conout(c);
    } else {
        check_break();
        if (file_read(HANDLE_IN, &c, 1) != 1) return CTRL_Z;
        if (echo) put_char(c);
    }
    return c;
}

// Zeile von Handle 0. Aus einer Datei gelesen, erscheint sie auch in der
// Ausgabe, als wäre sie getippt. Was nicht in den Puffer passt, fällt weg
static int input_line(uint8_t *buf)
{
    // Frühere Zeilen und Tab nur in COMMAND.COM, das Strg-C selbst behandelt, und
    // nicht bei kurzen Feldern wie dem Datum
    if (file_is_console(HANDLE_IN))
        return read_line(buf, *exec_handles_break() && buf[0] >= 80);

    char c = 0;
    int n = 0, max = buf[0], any = 0;
    if (max == 0) return 0;
    while (c != '\n' && file_read(HANDLE_IN, &c, 1) == 1 && c != CTRL_Z) {
        any = 1;
        if ((uint8_t)c >= 0x20 && n < max - 1) buf[2 + n++] = c;
    }
    buf[1] = n;
    buf[2 + n] = 0;
    if (!any) return ERR_END;
    put_str((const char *)&buf[2]);
    put_str("\r\n");
    return 0;
}

void bdos(struct frame *f)
{
    switch (f->x[8]) {
        case 0x01:          // Zeichen lesen, mit Echo
            f->x[0] = (uint8_t)input_char(1);
            break;
        case 0x02:          // Zeichen ausgeben
            check_break();
            put_char((char)f->x[0]);
            break;
        case 0x08:          // Zeichen lesen, ohne Echo
            f->x[0] = (uint8_t)input_char(0);
            break;
        case 0x09:          // Text ausgeben, endet mit 0
            check_break();
            put_str((const char *)f->x[0]);
            break;
        case 0x0A:          // Zeile lesen, x0 = Puffer
            check_break();
            f->x[0] = (uint64_t)input_line((uint8_t *)f->x[0]);
            break;
        case 0x0B:          // wartet ein Zeichen? 1 = ja
            check_break();
            f->x[0] = key_count > 0 || break_seen
                      || !file_is_console(HANDLE_IN);
            if (f->x[0] == 0) idle();
            break;
        case 0x33:          // Strg-C, siehe BREAK_...
            if (f->x[0] == BREAK_HANDLE) *exec_handles_break() = 1;
            if (f->x[0] == BREAK_CLEAR)  break_seen = 0;
            check_break();
            f->x[0] = break_seen;
            break;
        case 0x0E:          // aktuelles Laufwerk setzen, 0 = A:
            f->x[0] = (uint64_t)set_current_drive((int)f->x[0]);
            break;
        case 0x19:          // aktuelles Laufwerk abfragen
            f->x[0] = (uint64_t)get_current_drive();
            break;
        case 0x2A:          // Datum und Uhrzeit abfragen, x0 = Ziel.
        case 0x2C:          // Beide Nummern füllen alle Felder
            clock_get((struct date_time *)f->x[0]);
            break;
        case 0x2B:          // Datum setzen
            f->x[0] = (uint64_t)clock_set_date((struct date_time *)f->x[0]);
            break;
        case 0x2D:          // Uhrzeit setzen
            f->x[0] = (uint64_t)clock_set_time((struct date_time *)f->x[0]);
            break;
        case 0x36:          // Name, Größe und freier Platz eines Laufwerks
            f->x[0] = drive_info(f->x[0], (struct drive_info *)f->x[1]);
            break;
        case 0x4E:          // erste passende Datei suchen
            f->x[0] = find_first((const char *)f->x[0],
                                 (struct find_data *)f->x[1]);
            break;
        case 0x4F:          // nächste passende Datei
            f->x[0] = find_next((struct find_data *)f->x[0]);
            break;
        case 0x3B:          // aktuelles Verzeichnis setzen
            f->x[0] = (uint64_t)path_change((const char *)f->x[0]);
            break;
        case 0x39:          // Verzeichnis anlegen: x0 = Pfad
            f->x[0] = (uint64_t)dir_create((const char *)f->x[0]);
            break;
        case 0x3A:          // leeres Verzeichnis löschen: x0 = Pfad
            f->x[0] = (uint64_t)dir_delete((const char *)f->x[0]);
            break;
        case 0x3C:          // Datei anlegen oder leeren: x0 = Pfad,
                            // x1 = Attribute einer neuen Datei
            f->x[0] = (uint64_t)file_create((const char *)f->x[0],
                                            (int)f->x[1]);
            break;
        case 0x3D:          // Datei öffnen: x0 = Pfad, x1 = Modus
            f->x[0] = (uint64_t)file_open((const char *)f->x[0],
                                          (int)f->x[1]);
            break;
        case 0x3E:          // Datei schließen: x0 = Handle
            f->x[0] = (uint64_t)file_close((int)f->x[0]);
            break;
        case 0x3F:          // lesen: x0 = Handle, x1 = Puffer, x2 = Anzahl
            check_break();
            f->x[0] = (uint64_t)file_read((int)f->x[0], (void *)f->x[1],
                                          f->x[2]);
            break;
        case 0x40:          // schreiben, Parameter wie bei 3Fh
            check_break();
            f->x[0] = (uint64_t)file_write((int)f->x[0],
                                           (const void *)f->x[1], f->x[2]);
            break;
        case 0x41:          // Datei löschen: x0 = Pfad
            f->x[0] = (uint64_t)file_delete((const char *)f->x[0]);
            break;
        case 0x42:          // springen: x0 = Handle, x1 = Abstand, x2 = ab wo
            f->x[0] = (uint64_t)file_seek((int)f->x[0], (int64_t)f->x[1],
                                          (int)f->x[2]);
            break;
        case 0x43:          // Attribute lesen, negativ = nicht gefunden
            f->x[0] = get_attr((const char *)f->x[0]);
            break;
        case 0x7143:        // Attribute setzen: x0 = Pfad, x1 = Attribute
            f->x[0] = (uint64_t)file_set_attr((const char *)f->x[0],
                                              (int)f->x[1]);
            break;
        case 0x44:          // Handle x0: 1 = Konsole, 0 = Datei oder NUL
            f->x[0] = (uint64_t)file_is_console((int)f->x[0]);
            break;
        case 0x46:          // umleiten: x1 = 0 bis 2 zeigt künftig auf x0.
                            // Liefert die alte Zuordnung
            f->x[0] = (uint64_t)file_redirect((int)f->x[0], (int)f->x[1]);
            break;
        case 0x47:          // aktuelles Verzeichnis eines Laufwerks,
                            // ohne "A:\" davor
            f->x[0] = (uint64_t)path_current(drive_number(f->x[0]),
                                             (char *)f->x[1]);
            break;
        case 0x56:          // umbenennen, verschieben: x0 = alt, x1 = neu
            f->x[0] = (uint64_t)file_rename((const char *)f->x[0],
                                            (const char *)f->x[1]);
            break;
        case 0x57:          // Zeit setzen: x0 = Handle, x1 = Datum, x2 = Zeit
            f->x[0] = (uint64_t)file_set_time((int)f->x[0],
                                              (uint16_t)f->x[1],
                                              (uint16_t)f->x[2]);
            break;
        case 0x60:          // vollständigen Pfad bilden
            f->x[0] = (uint64_t)path_full((const char *)f->x[0],
                                          (char *)f->x[1]);
            break;
        case 0x48:          // Speicher anfordern: x0 = Bytes. Liefert die
                            // Adresse, 0 = so viel ist nicht frei
            f->x[0] = memory_allocate(f->x[0]);
            break;
        case 0x49:          // und zurückgeben: x0 = Adresse
            f->x[0] = (uint64_t)memory_free(f->x[0]);
            break;
        case 0x4B:          // Programm starten: x0 = Name, x1 = Parameter,
                            // x2 = Umgebung oder 0. Liefert 0 oder ERR_...
            f->x[0] = (uint64_t)exec((const char *)f->x[0],
                                     (const char *)f->x[1],
                                     (const char *)f->x[2]);
            break;
        case 0x4D:          // Rückgabewert des letzten Programms
            f->x[0] = exec_code();
            break;
        case 0x4C:          // Programm beenden, Code in x0
            exit_user(f->x[0]);
        // Ab 100h: Bildschirm, bei DOS Sache des BIOS (int 10h)
        case 0x100:         // Grafik an oder aus, liefert den alten Wert
            f->x[0] = (uint64_t)bios.graphics(f->x[0] != 0);
            break;
        case 0x101:         // Bild zeichnen: x0 = Zeiger, siehe image.h
            bios.draw((const struct image *)f->x[0]);
            break;
        case 0x102:         // Text vom Bildschirm holen: x0 = Platz für
                            // 80 x 30 Zellen zu 16 Bits, siehe console.h
            f->x[0] = (uint64_t)bios.read_text((uint16_t *)f->x[0]);
            break;
        // Geräte und Laufwerke, siehe devices.h
        case 0x103:         // jetzt nachsehen, ob sich etwas geändert hat
            check_devices();
            f->x[0] = 0;
            break;
        case 0x104:         // PCI-Gerät: x0 = Nummer ab 0, x1 = Zeiger.
                            // Negativ = keines mehr, ebenso bei 105h
            f->x[0] = (uint64_t)bios.pci_device(f->x[0],
                                                (struct pci_info *)f->x[1]);
            break;
        case 0x105:         // USB-Gerät, Parameter wie bei 104h
            f->x[0] = (uint64_t)bios.usb_device(f->x[0],
                                                (struct usb_info *)f->x[1]);
            break;
        case 0x106:         // Ort eines Laufwerks: x0 wie bei 36h, x1 = Zeiger
            f->x[0] = drive_place(drive_number(f->x[0]),
                                  (struct drive_place *)f->x[1]) == 0
                      ? 0 : (uint64_t)ERR_DRIVE;
            break;
        default:            // unbekannte Funktion
            f->x[0] = (uint64_t)-1;
    }
}
