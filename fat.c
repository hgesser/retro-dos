// Retro-DOS
// fat.c: FAT32 lesen

#include "bios.h"
#include "bdos.h"
#include "clock.h"
#include "fat.h"

// gemeinsamer Puffer, gilt nur bis zum nächsten Lesen
static uint8_t  sector[512];
static int      sector_dev = -1;        // was gerade darin steht,
static uint32_t sector_block;           // -1 = nichts Gültiges

// Block nach sector lesen, wenn er nicht schon dort ist
static int load_sector(int dev, uint32_t block)
{
    if (dev == sector_dev && block == sector_block) return 0;
    sector_dev = -1;
    if (bios.read_block(dev, block, sector) != 0) return -1;
    sector_dev   = dev;
    sector_block = block;
    return 0;
}

// Puffer für einen Block benutzen, der ganz neu geschrieben wird
static void claim_sector(int dev, uint32_t block)
{
    sector_dev   = dev;
    sector_block = block;
}

// geänderten Puffer zurückschreiben
static int store_sector(void)
{
    if (bios.write_block(sector_dev, sector_block, sector) == 0) return 0;
    sector_dev = -1;                // so steht es nicht auf dem Medium
    return -1;
}

// Zahlen lesen, niedrigstes Byte zuerst
static uint32_t get16(const uint8_t *p)
{
    return p[0] | p[1] << 8;
}

static uint32_t get32(const uint8_t *p)
{
    return get16(p) | get16(p + 2) << 16;
}

static void put16(uint8_t *p, uint32_t v)
{
    p[0] = v;
    p[1] = v >> 8;
}

static void put32(uint8_t *p, uint32_t v)
{
    put16(p, v);
    put16(p + 2, v >> 16);
}

// FSInfo-Block nach sector lesen, 0 = gültig
static int load_info(const struct volume *v)
{
    if (load_sector(v->dev, v->info_block) != 0) return -1;
    return get32(&sector[0]) == 0x41615252
           && get32(&sector[484]) == 0x61417272 ? 0 : -1;
}

// Steht in sector der Bootsektor einer FAT32-Partition? Er beginnt mit
// einem Sprungbefehl und nennt sein Dateisystem
static int is_fat32_boot(void)
{
    static const char name[] = "FAT32";
    if (sector[0] != 0xEB && sector[0] != 0xE9) return 0;
    for (int i = 0; i < 5; i++)
        if (sector[82 + i] != name[i]) return 0;
    return 1;
}

int fat_mount(struct volume *v, int dev, int partition)
{
    v->cluster_size = 0;
    sector_dev = -1;                // könnte ein neues Medium sein
    if (partition < 0 || partition > 3) return -1;

    // MBR: Eintrag der Partition lesen
    if (load_sector(dev, 0) != 0) return -1;
    if (get16(&sector[510]) != 0xAA55) return -1;
    uint32_t part = 0;
    if (partition != 0 || !is_fat32_boot()) {
        const uint8_t *entry = &sector[446 + 16 * partition];
        uint8_t type = entry[4];
        if (type != 0x0B && type != 0x0C) return -1;    // FAT32
        part = get32(&entry[8]);
    }   // sonst ist der Datenträger nicht partitioniert, wie eine Diskette

    // Bootsektor der Partition
    if (load_sector(dev, part) != 0) return -1;
    if (get16(&sector[510]) != 0xAA55) return -1;
    if (get16(&sector[11]) != 512) return -1;       // Bytes pro Block

    v->dev          = dev;
    v->fat_start    = part + get16(&sector[14]);       // + reservierte Blöcke
    v->data_start   = v->fat_start + sector[16] * get32(&sector[36]);
                                        // Anzahl der FATs * Größe einer FAT
    v->root_cluster = get32(&sector[44]);
    v->info_block   = part + get16(&sector[48]);
    if (sector[13] == 0) return -1;
    v->cluster_count = (get32(&sector[32]) - (v->data_start - part))
                       / sector[13];
    v->cluster_size = sector[13];
    v->fat_count    = sector[16];
    v->fat_size     = get32(&sector[36]);
    v->free         = FREE_UNKNOWN;
    v->next_free    = 2;

    // Meist stehen die freien Cluster schon fertig im FSInfo-Block
    if (load_info(v) == 0) {
        if (get32(&sector[488]) <= v->cluster_count)
            v->free = get32(&sector[488]);
        if (get32(&sector[492]) < v->cluster_count + 2)
            v->next_free = get32(&sector[492]);
        if (v->next_free < 2)
            v->next_free = 2;
    }
    return 0;
}

// Die Zählung der Cluster beginnt bei 2
static uint32_t cluster_block(const struct volume *v, uint32_t cluster)
{
    return v->data_start + (cluster - 2) * v->cluster_size;
}

// nächster Cluster der Kette, 0 = Ende (überschreibt sector)
static uint32_t next_cluster(const struct volume *v, uint32_t cluster)
{
    // 128 Einträge zu 4 Bytes pro Block
    if (load_sector(v->dev, v->fat_start + cluster / 128) != 0)
        return 0;
    uint32_t next = get32(&sector[cluster % 128 * 4]) & 0x0FFFFFFF;
    if (next < 2 || next >= 0x0FFFFFF7)     // defekt oder Ende
        return 0;
    return next;
}

// Unicode-Werte der CP437-Zeichen 0x80 bis 0xFF
static const uint16_t cp437[128] = {
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7,
    0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
    0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9,
    0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
    0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA,
    0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
    0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556,
    0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
    0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F,
    0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
    0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B,
    0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
    0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4,
    0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
    0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248,
    0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0,
};

static char from_unicode(uint32_t u)
{
    if (u < 0x80) return u;
    for (int i = 0; i < 128; i++)
        if (cp437[i] == u) return 0x80 + i;
    return '_';                         // gibt es in CP437 nicht
}

// Großbuchstaben, auch für Umlaute in CP437
static uint8_t upper(uint8_t c)
{
    if (c >= 'a' && c <= 'z') return c - ('a' - 'A');
    switch (c) {
        case 0x84: return 0x8E;         // ä
        case 0x94: return 0x99;         // ö
        case 0x81: return 0x9A;         // ü
        case 0x82: return 0x90;         // é
        case 0x86: return 0x8F;         // å
        case 0x87: return 0x80;         // ç
        case 0x91: return 0x92;         // æ
        case 0xA4: return 0xA5;         // ñ
    }
    return c;
}

int same_name(const char *a, const char *b)
{
    while (*a && upper(*a) == upper(*b)) { a++; b++; }
    return upper(*a) == upper(*b);
}

// * steht für beliebig viele Zeichen, ? für eines
int match_name(const char *p, const char *n)
{
    const char *star = 0, *back = 0;    // letzter Stern, zugehörige Stelle

    while (*n) {
        if (*p == '*') {
            star = p++;
            back = n;
        } else if (*p && (*p == '?' || upper(*p) == upper(*n))) {
            p++;
            n++;
        } else if (star) {              // der Stern nimmt eins mehr
            p = star + 1;
            n = ++back;
        } else {
            return 0;
        }
    }
    while (*p == '*') p++;
    if (p[0] == '.' && p[1] == '*' && p[2] == 0)
        return 1;                       // *.* passt auch ohne Endung
    return *p == 0;
}

// Prüfsumme des kurzen Namens, steht in jedem Teil des langen
static uint8_t lfn_checksum(const uint8_t *short_name)
{
    uint8_t sum = 0;
    for (int i = 0; i < 11; i++)
        sum = (sum >> 1 | sum << 7) + short_name[i];
    return sum;
}

// Plätze der 13 Zeichen in einem Teil
static const uint8_t lfn_offset[13] = {
    1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30
};

// 13 Zeichen eines Teils nach name übertragen, nr zählt ab 1
static void lfn_part(char *name, int nr, const uint8_t *e)
{
    int pos = (nr - 1) * 13;
    for (int i = 0; i < 13 && pos < FAT_NAME_SIZE - 1; i++) {
        uint32_t u = get16(&e[lfn_offset[i]]);
        if (u == 0xFFFF) u = 0;         // Füllzeichen hinter dem Ende
        name[pos++] = from_unicode(u);
    }
}

// "HELLO   COM" -> "HELLO.COM". In Byte 12 merken sich neuere
// Systeme, ob Name (0x08) und Endung (0x10) klein geschrieben sind
static void copy_short(char *dst, const uint8_t *e, uint8_t flags)
{
    for (int i = 0; i < 11; i++) {
        if (e[i] == ' ') continue;
        if (i >= 8 && (i == 8 || e[i - 1] == ' ')) *dst++ = '.';
        uint8_t c = e[i];
        if (i == 0 && c == 0x05) c = 0xE5;      // 0xE5 hieße gelöscht
        if ((flags & (i < 8 ? 0x08 : 0x10)) && c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        *dst++ = c;
    }
    *dst = 0;
}

// nächster roher Eintrag (32 Bytes), 0 = Ende. Er liegt in sector,
// gilt also nur bis zum nächsten Lesen
static const uint8_t *next_raw(const struct volume *v, struct dir_pos *p)
{
    while (p->cluster != 0) {
        if (p->index == v->cluster_size * 16) {     // 16 Einträge pro Block
            p->cluster = next_cluster(v, p->cluster);
            p->index = 0;
            continue;
        }
        uint32_t block = cluster_block(v, p->cluster) + p->index / 16;
        if (load_sector(v->dev, block) != 0)
            break;
        const uint8_t *e = &sector[p->index % 16 * 32];
        p->index++;
        if (e[0] == 0x00) break;        // Ende des Verzeichnisses
        return e;
    }
    p->cluster = 0;
    return 0;
}

// nächste Datei oder nächstes Verzeichnis, 0 = Ende.
// Die Teile eines langen Namens stehen vor dem kurzen Eintrag,
// der letzte Teil zuerst
int fat_next(const struct volume *v, struct dir_pos *p, struct fat_entry *f)
{
    int     left = -1;          // noch fehlende Teile, -1 = kein langer Name
    uint8_t sum = 0;
    const uint8_t *e;

    while ((e = next_raw(v, p))) {
        struct dir_pos here = { p->cluster, p->index - 1 };
        if (e[0] == 0xE5) {             // gelöscht
            left = -1;
            continue;
        }
        if ((e[11] & 0x3F) == ATTR_LFN) {
            int nr = e[0] & 0x1F;
            if (e[0] & 0x40) {          // letzter Teil, hier geht es los
                left = nr >= 1 && nr <= 20 ? nr : -1;
                sum = e[13];
                f->start = here;
                f->slots = nr + 1;
                f->name[nr * 13 < FAT_NAME_SIZE ? nr * 13
                                                : FAT_NAME_SIZE - 1] = 0;
            }
            if (left < 1 || nr != left || e[13] != sum) {
                left = -1;              // passt nicht zusammen
                continue;
            }
            lfn_part(f->name, nr, e);
            left--;
            continue;
        }
        if (e[11] & ATTR_LABEL) {
            left = -1;
            continue;
        }

        copy_short(f->short_name, e, 0);
        if (left != 0 || lfn_checksum(e) != sum) {
            copy_short(f->name, e, e[12]);      // kein gültiger langer Name
            f->start = here;
            f->slots = 1;
        }
        f->pos     = here;
        f->attr    = e[11];
        f->cluster = get16(&e[20]) << 16 | get16(&e[26]);
        f->size    = get32(&e[28]);
        f->time    = get16(&e[22]);
        f->date    = get16(&e[24]);
        return 1;
    }
    return 0;
}

void fat_first(uint32_t dir, struct dir_pos *p)
{
    p->cluster = dir;
    p->index = 0;
}

// Der Datenträgername ist ein besonderer Eintrag im Hauptverzeichnis
void fat_label(const struct volume *v, char *label)
{
    struct dir_pos p;
    const uint8_t *e;
    int n = 0;

    fat_first(v->root_cluster, &p);
    while ((e = next_raw(v, &p))) {
        if (e[0] == 0xE5 || (e[11] & 0x3F) == ATTR_LFN) continue;
        if (!(e[11] & ATTR_LABEL)) continue;
        for (int i = 0; i < 11; i++) {
            label[i] = e[i];
            if (e[i] != ' ') n = i + 1;     // Leerzeichen am Ende weg
        }
        break;
    }
    label[n] = 0;
}

uint32_t fat_free(struct volume *v)
{
    if (v->free != FREE_UNKNOWN) return v->free;

    // die Nullen in der FAT zählen
    uint32_t count = 0;
    for (uint32_t c = 0; c < v->cluster_count + 2; c++) {
        if (load_sector(v->dev, v->fat_start + c / 128) != 0)
            return count;
        if (c >= 2 && (get32(&sector[c % 128 * 4]) & 0x0FFFFFFF) == 0)
            count++;
    }
    v->free = count;
    return count;
}

int fat_find(const struct volume *v, uint32_t dir, const char *name,
             struct fat_entry *f)
{
    struct dir_pos p;
    fat_first(dir, &p);
    while (fat_next(v, &p, f)) {
        if (same_name(name, f->name) || same_name(name, f->short_name))
            return 0;
    }
    return -1;
}

void fat_open(struct fat_cursor *c, const struct fat_entry *f)
{
    c->first   = f->cluster;
    c->size    = f->size;
    c->cluster = 0;
    c->index   = 0;
}

int64_t fat_read_at(const struct volume *v, struct fat_cursor *c,
                    uint32_t pos, void *dst, uint64_t n)
{
    const uint32_t cluster_bytes = v->cluster_size * 512;
    uint8_t *d = dst;

    if (pos >= c->size) return 0;
    if (n > c->size - pos) n = c->size - pos;

    uint64_t left = n;
    while (left > 0) {
        // zum richtigen Cluster gehen, rückwärts nur von vorn
        uint32_t want = pos / cluster_bytes;
        if (c->cluster == 0 || want < c->index) {
            c->cluster = c->first;
            c->index = 0;
        }
        while (c->cluster != 0 && c->index < want) {
            c->cluster = next_cluster(v, c->cluster);
            c->index++;
        }
        if (c->cluster < 2) return -1;      // Kette endet zu früh

        uint32_t block = cluster_block(v, c->cluster)
                         + pos % cluster_bytes / 512;
        if (load_sector(v->dev, block) != 0) return -1;

        uint32_t offset = pos % 512;
        uint32_t part = 512 - offset;       // Rest dieses Blocks
        if (part > left) part = left;
        for (uint32_t i = 0; i < part; i++)
            *d++ = sector[offset + i];
        pos  += part;
        left -= part;
    }
    return n;
}

int fat_read(const struct volume *v, const struct fat_entry *f, void *dst)
{
    struct fat_cursor c;
    fat_open(&c, f);
    return fat_read_at(v, &c, 0, dst, f->size) == f->size ? 0 : -1;
}

// ---- Schreiben ----

// Eintrag der FAT lesen, -1 = Fehler
static int64_t get_fat(const struct volume *v, uint32_t cluster)
{
    if (cluster < 2 || cluster >= v->cluster_count + 2) return -1;
    if (load_sector(v->dev, v->fat_start + cluster / 128) != 0) return -1;
    return get32(&sector[cluster % 128 * 4]) & 0x0FFFFFFF;
}

// Eintrag in allen Kopien der FAT ändern
static int put_fat(const struct volume *v, uint32_t cluster, uint32_t value)
{
    if (get_fat(v, cluster) < 0) return -1;     // liest auch den Block
    uint8_t *p = &sector[cluster % 128 * 4];
    put32(p, (get32(p) & 0xF0000000) | value);  // obere 4 Bits bleiben

    for (uint32_t i = 0; i < v->fat_count; i++)
        if (bios.write_block(v->dev, sector_block + i * v->fat_size,
                             sector) != 0) {
            sector_dev = -1;
            return -1;
        }
    return 0;
}

#define CHAIN_END 0x0FFFFFFF

// freien Cluster belegen und an prev anhängen (0 = neue Kette).
// 0 = kein Platz mehr oder Fehler
static uint32_t allocate(struct volume *v, uint32_t prev)
{
    uint32_t c = v->next_free;
    for (uint32_t i = 0; i < v->cluster_count; i++, c++) {
        if (c >= v->cluster_count + 2) c = 2;       // von vorn weiter
        int64_t value = get_fat(v, c);
        if (value < 0) return 0;
        if (value != 0) continue;

        if (put_fat(v, c, CHAIN_END) != 0) return 0;
        if (prev && put_fat(v, prev, c) != 0) return 0;
        v->next_free = c + 1;
        if (v->free != FREE_UNKNOWN) v->free--;
        return c;
    }
    return 0;
}

int fat_release(struct volume *v, uint32_t first)
{
    uint32_t c = first;
    while (c >= 2 && c < v->cluster_count + 2) {
        int64_t next = get_fat(v, c);
        if (next < 0) return ERR_NOT_FOUND;
        if (next == 0) break;                       // war schon frei
        if (put_fat(v, c, 0) != 0) return ERR_NOT_FOUND;
        if (v->free != FREE_UNKNOWN) v->free++;
        if (c < v->next_free) v->next_free = c;
        c = next;
    }
    return 0;
}

int fat_flush(struct volume *v)
{
    if (load_info(v) != 0) return 0;                // gibt es hier nicht
    put32(&sector[488], v->free);
    put32(&sector[492], v->next_free);
    return store_sector() == 0 ? 0 : ERR_NOT_FOUND;
}

int64_t fat_write_at(struct volume *v, struct fat_cursor *c,
                     uint32_t pos, const void *src, uint64_t n)
{
    static const uint8_t zeros[64];
    const uint32_t cluster_bytes = v->cluster_size * 512;
    const uint8_t *s = src;

    // hinter das Ende gesprungen: die Lücke mit Nullen füllen
    while (c->size < pos) {
        uint32_t gap = pos - c->size;
        if (gap > sizeof zeros) gap = sizeof zeros;
        if (fat_write_at(v, c, c->size, zeros, gap) != gap) return 0;
    }
    if (n > 0xFFFFFFFF - pos) n = 0xFFFFFFFF - pos;     // höchstens 4 GB

    uint64_t left = n;
    while (left > 0) {
        if (c->first == 0) {                        // Datei war leer
            c->first = allocate(v, 0);
            if (c->first == 0) break;
            c->cluster = 0;
        }
        uint32_t want = pos / cluster_bytes;
        if (c->cluster == 0 || want < c->index) {
            c->cluster = c->first;
            c->index = 0;
        }
        while (c->index < want) {
            int64_t next = get_fat(v, c->cluster);
            if (next >= 0x0FFFFFF8)                 // Kette verlängern
                next = allocate(v, c->cluster);
            if (next < 2) return n - left;          // voll oder Fehler
            c->cluster = next;
            c->index++;
        }

        uint32_t block = cluster_block(v, c->cluster)
                         + pos % cluster_bytes / 512;
        uint32_t offset = pos % 512;
        uint32_t part = 512 - offset;
        if (part > left) part = left;
        if (part == 512)
            claim_sector(v->dev, block);
        else if (load_sector(v->dev, block) != 0)
            break;
        for (uint32_t i = 0; i < part; i++)
            sector[offset + i] = *s++;
        if (store_sector() != 0) break;

        pos  += part;
        left -= part;
        if (pos > c->size) c->size = pos;
    }
    return n - left;
}

// ---- Einträge anlegen und löschen ----

// Block mit diesem Platz nach sector lesen, 0 = Fehler
static uint8_t *load_slot(const struct volume *v, const struct dir_pos *p)
{
    uint32_t block = cluster_block(v, p->cluster) + p->index / 16;
    if (load_sector(v->dev, block) != 0) return 0;
    return &sector[p->index % 16 * 32];
}

// einen Platz weiter, 0 = das Verzeichnis ist hier zu Ende
static int next_slot(const struct volume *v, struct dir_pos *p)
{
    if (++p->index < v->cluster_size * 16) return 1;
    p->index = 0;
    p->cluster = next_cluster(v, p->cluster);
    return p->cluster != 0;
}

static int contains(const char *set, char c)
{
    for (; *set; set++)
        if (*set == c) return 1;
    return 0;
}

// Name prüfen und übernehmen. Punkte und Leerzeichen am Ende
// fallen weg, wie bei Windows 95
static int clean_name(char *dst, const char *src)
{
    int n = 0, end = 0;
    for (; *src == ' '; src++)
        ;
    for (; *src; src++) {
        if ((uint8_t)*src < 0x20 || contains("\"*/:<>?\\|", *src))
            return ERR_NAME;
        if (n == FAT_NAME_SIZE - 1) return ERR_NAME;
        dst[n++] = *src;
        if (*src != '.' && *src != ' ') end = n;
    }
    dst[end] = 0;
    if (same_name(dst, "con") || same_name(dst, "nul"))
        return ERR_NAME;                    // das sind Geräte
    return end > 0 ? 0 : ERR_NAME;
}

// "Ein langer Name.html" -> "EINLANGEHTM".
// Liefert 1, wenn dabei nichts verloren ging
static int make_short(uint8_t *dst, const char *name)
{
    const char *dot = 0;
    int n = 0, exact = 1;

    for (int i = 0; i < 11; i++)
        dst[i] = ' ';
    while (*name == '.') {                  // ".profile"
        name++;
        exact = 0;
    }
    for (const char *s = name; *s; s++)
        if (*s == '.') dot = s;             // der letzte Punkt zählt

    int limit = 8;
    for (const char *s = name; *s; s++) {
        if (s == dot) {
            n = 8;
            limit = 11;
            continue;
        }
        if (*s == ' ' || *s == '.' || n == limit) {
            exact = 0;
            continue;
        }
        if (contains("+,;=[]", *s)) {
            dst[n++] = '_';
            exact = 0;
        } else {
            dst[n++] = upper(*s);
        }
    }
    if (dst[0] == 0xE5) dst[0] = 0x05;      // 0xE5 hieße gelöscht
    return exact;
}

static int same_pos(const struct dir_pos *a, const struct dir_pos *b)
{
    return a->cluster == b->cluster && a->index == b->index;
}

// skip: diesen Eintrag nicht beachten, weil er gleich wegfällt, oder 0
static int short_exists(const struct volume *v, uint32_t dir,
                        const uint8_t *short_name, const struct dir_pos *skip)
{
    struct dir_pos p;
    const uint8_t *e;

    fat_first(dir, &p);
    while ((e = next_raw(v, &p))) {
        struct dir_pos here = { p.cluster, p.index - 1 };
        if (e[0] == 0xE5 || (e[11] & ATTR_LABEL)) continue;
        if (skip && same_pos(&here, skip)) continue;
        int i = 0;
        while (i < 11 && e[i] == short_name[i]) i++;
        if (i == 11) return 1;
    }
    return 0;
}

// "EINLANGEHTM" -> "EINLAN~1HTM", mit der ersten freien Nummer
static int number_short(const struct volume *v, uint32_t dir, uint8_t *name,
                        const struct dir_pos *skip)
{
    uint8_t base[8];
    int length = 0;
    for (int i = 0; i < 8; i++) {
        base[i] = name[i];
        if (base[i] != ' ') length = i + 1;
    }
    for (uint32_t nr = 1; nr < 1000000; nr++) {
        char digits[6];
        int n = 0;
        for (uint32_t x = nr; x > 0; x /= 10)
            digits[n++] = '0' + x % 10;

        int pos = length < 7 - n ? length : 7 - n;
        for (int i = 0; i < 8; i++)
            name[i] = i < pos ? base[i] : ' ';
        name[pos++] = '~';
        while (n > 0)
            name[pos++] = digits[--n];
        if (!short_exists(v, dir, name, skip)) return 0;
    }
    return ERR_FULL;
}

static int clear_cluster(const struct volume *v, uint32_t cluster)
{
    for (uint32_t b = 0; b < v->cluster_size; b++) {
        claim_sector(v->dev, cluster_block(v, cluster) + b);
        for (int i = 0; i < 512; i++)
            sector[i] = 0;
        if (store_sector() != 0) return -1;
    }
    return 0;
}

// need freie Plätze hintereinander suchen, notfalls das
// Verzeichnis um einen Cluster verlängern
static int find_slots(struct volume *v, uint32_t dir, uint32_t need,
                      struct dir_pos *start)
{
    struct dir_pos p = { dir, 0 };
    uint32_t run = 0;
    int ended = 0;                      // hinter dem Ende ist alles frei

    for (;;) {
        uint8_t *e = load_slot(v, &p);
        if (!e) return ERR_NOT_FOUND;
        if (e[0] == 0x00) ended = 1;
        if (ended || e[0] == 0xE5) {
            if (run == 0) *start = p;
            run++;
        } else {
            run = 0;
        }
        uint32_t cluster = p.cluster;
        int more = next_slot(v, &p);

        if (run == need) {
            // das Ende hinter die neuen Einträge verschieben
            if (ended && more) {
                e = load_slot(v, &p);
                if (!e) return ERR_NOT_FOUND;
                e[0] = 0x00;
                if (store_sector() != 0) return ERR_NOT_FOUND;
            }
            return 0;
        }
        if (!more) {
            if (get_fat(v, cluster) < 0x0FFFFFF8)
                return ERR_NOT_FOUND;       // Lesefehler, nicht das Ende
            p.cluster = allocate(v, cluster);
            p.index = 0;
            if (p.cluster == 0) return ERR_FULL;
            if (clear_cluster(v, p.cluster) != 0) return ERR_NOT_FOUND;
        }
    }
}

// Teil nr eines langen Namens in einen Platz schreiben
static void write_lfn(uint8_t *e, const char *name, int length,
                      int nr, int parts, uint8_t sum)
{
    for (int i = 0; i < 32; i++)
        e[i] = 0;
    e[0]  = nr | (nr == parts ? 0x40 : 0);
    e[11] = ATTR_LFN;
    e[13] = sum;
    for (int i = 0; i < 13; i++) {
        int pos = (nr - 1) * 13 + i;
        uint32_t u = 0xFFFF;                    // Füllzeichen
        if (pos < length) {
            uint8_t c = name[pos];
            u = c < 0x80 ? c : cp437[c - 0x80];
        } else if (pos == length) {
            u = 0;
        }
        put16(&e[lfn_offset[i]], u);
    }
}

// Kurzen Eintrag mit der jetzigen Zeit vorbereiten, noch ohne Namen
static void make_raw(uint8_t *raw, uint8_t attr, uint32_t cluster,
                     struct fat_entry *f)
{
    f->attr    = attr;
    f->cluster = cluster;
    f->size    = 0;
    clock_fat(&f->date, &f->time);

    for (int i = 0; i < 32; i++)
        raw[i] = 0;
    raw[11] = attr;
    put16(&raw[14], f->time);                   // angelegt
    put16(&raw[16], f->date);
    put16(&raw[18], f->date);                   // letzter Zugriff
    put16(&raw[20], cluster >> 16);
    put16(&raw[22], f->time);                   // letzte Änderung
    put16(&raw[24], f->date);
    put16(&raw[26], cluster);
}

// Eintrag raw unter einem neuen Namen in dir schreiben.
// Füllt in f die Namen und die Plätze aus
static int new_entry(struct volume *v, uint32_t dir, const char *name,
                     const uint8_t *raw, const struct dir_pos *skip,
                     struct fat_entry *f)
{
    uint8_t short_name[11];
    struct fat_entry other;
    struct dir_pos p;

    int r = clean_name(f->name, name);
    if (r != 0) return r;

    fat_first(dir, &p);
    while (fat_next(v, &p, &other)) {
        if (skip && same_pos(&other.pos, skip)) continue;
        if (same_name(f->name, other.name)
            || same_name(f->name, other.short_name))
            return ERR_EXISTS;
    }
    if (!make_short(short_name, f->name)
        || short_exists(v, dir, short_name, skip)) {
        r = number_short(v, dir, short_name, skip);
        if (r != 0) return r;
    }
    copy_short(f->short_name, short_name, 0);

    // Ein langer Name ist nur unnötig, wenn beide genau gleich sind
    int length = 0, same = 1;
    for (; f->name[length]; length++)
        if (length > 12 || f->name[length] != f->short_name[length]) same = 0;
    if (length > 12 || f->short_name[length] != 0) same = 0;
    int parts = same ? 0 : (length + 12) / 13;

    r = find_slots(v, dir, parts + 1, &f->start);
    if (r != 0) return r;

    p = f->start;
    uint8_t sum = lfn_checksum(short_name);
    for (int nr = parts; nr > 0; nr--) {        // letzter Teil zuerst
        uint8_t *e = load_slot(v, &p);
        if (!e) return ERR_NOT_FOUND;
        write_lfn(e, f->name, length, nr, parts, sum);
        if (store_sector() != 0) return ERR_NOT_FOUND;
        next_slot(v, &p);
    }
    f->slots = parts + 1;
    f->pos   = p;

    uint8_t *e = load_slot(v, &p);
    if (!e) return ERR_NOT_FOUND;
    for (int i = 0; i < 32; i++)
        e[i] = i < 11 ? short_name[i] : raw[i];
    e[12] = 0;                                  // Kleinschreibung nach NT
    return store_sector() == 0 ? 0 : ERR_NOT_FOUND;
}

int fat_create(struct volume *v, uint32_t dir, const char *name,
               uint8_t attr, struct fat_entry *f)
{
    uint8_t raw[32];
    make_raw(raw, attr, 0, f);
    int r = new_entry(v, dir, name, raw, 0, f);
    return r != 0 ? r : fat_flush(v);
}

// ".." nennt für das Hauptverzeichnis den Cluster 0
static uint32_t parent_cluster(const struct volume *v, uint32_t dir)
{
    return dir == v->root_cluster ? 0 : dir;
}

int fat_mkdir(struct volume *v, uint32_t dir, const char *name)
{
    struct fat_entry f;
    uint8_t raw[32];

    uint32_t cluster = allocate(v, 0);
    if (cluster == 0) return ERR_FULL;
    make_raw(raw, ATTR_DIR, cluster, &f);

    int r = ERR_NOT_FOUND;
    if (clear_cluster(v, cluster) == 0) {
        struct dir_pos p = { cluster, 0 };
        uint8_t *e = load_slot(v, &p);
        if (e) {
            for (int i = 0; i < 32; i++) {
                e[i]      = i == 0 ? '.' : i < 11 ? ' ' : raw[i];
                e[32 + i] = i <= 1 ? '.' : i < 11 ? ' ' : raw[i];
            }
            put16(&e[32 + 20], parent_cluster(v, dir) >> 16);
            put16(&e[32 + 26], parent_cluster(v, dir));
            if (store_sector() == 0)
                r = new_entry(v, dir, name, raw, 0, &f);
        }
    }
    if (r != 0) fat_release(v, cluster);
    int flushed = fat_flush(v);
    return r != 0 ? r : flushed;
}

int fat_empty(const struct volume *v, uint32_t dir)
{
    struct dir_pos p = { dir, 0 };
    for (;;) {
        const uint8_t *e = load_slot(v, &p);
        if (!e) return ERR_NOT_FOUND;
        if (e[0] == 0x00) return 0;             // dahinter ist alles frei
        if (e[0] != 0xE5 && e[0] != '.' && !(e[11] & ATTR_LABEL))
            return ERR_NOT_EMPTY;
        uint32_t cluster = p.cluster;
        if (!next_slot(v, &p))
            return get_fat(v, cluster) >= 0x0FFFFFF8 ? 0 : ERR_NOT_FOUND;
    }
}

// Plätze eines Eintrags als gelöscht markieren
static int remove_entry(const struct volume *v, const struct fat_entry *f)
{
    struct dir_pos p = f->start;
    for (uint32_t i = 0; i < f->slots; i++) {
        uint8_t *e = load_slot(v, &p);
        if (!e) return ERR_NOT_FOUND;
        e[0] = 0xE5;
        if (store_sector() != 0) return ERR_NOT_FOUND;
        if (i + 1 < f->slots && !next_slot(v, &p)) break;
    }
    return 0;
}

int fat_rename(struct volume *v, const struct fat_entry *old,
               uint32_t dir, const char *name)
{
    struct fat_entry f;
    uint8_t raw[32];

    const uint8_t *e = load_slot(v, &old->pos);
    if (!e) return ERR_NOT_FOUND;
    for (int i = 0; i < 32; i++)
        raw[i] = e[i];

    // Erst der neue Eintrag, dann fällt der alte weg. Geht das
    // Anlegen schief, ist noch alles da
    int r = new_entry(v, dir, name, raw, &old->pos, &f);
    if (r == 0) r = remove_entry(v, old);

    if (r == 0 && (old->attr & ATTR_DIR)) {     // ".." zeigt nach oben
        struct dir_pos p = { old->cluster, 1 };
        uint8_t *up = load_slot(v, &p);
        if (!up) return ERR_NOT_FOUND;
        if (up[0] == '.' && up[1] == '.') {
            put16(&up[20], parent_cluster(v, dir) >> 16);
            put16(&up[26], parent_cluster(v, dir));
            if (store_sector() != 0) return ERR_NOT_FOUND;
        }
    }
    int flushed = fat_flush(v);
    return r != 0 ? r : flushed;
}

int fat_update(struct volume *v, const struct fat_entry *f)
{
    uint8_t *e = load_slot(v, &f->pos);
    if (!e) return ERR_NOT_FOUND;
    e[11] = f->attr;
    put16(&e[18], f->date);                     // letzter Zugriff
    put16(&e[20], f->cluster >> 16);
    put16(&e[22], f->time);                     // letzte Änderung
    put16(&e[24], f->date);
    put16(&e[26], f->cluster);
    put32(&e[28], f->size);
    return store_sector() == 0 ? 0 : ERR_NOT_FOUND;
}

int fat_delete(struct volume *v, const struct fat_entry *f)
{
    int r = remove_entry(v, f);
    if (r == 0) r = fat_release(v, f->cluster);
    return r != 0 ? r : fat_flush(v);
}
