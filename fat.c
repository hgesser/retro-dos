// Retro-DOS
// fat.c: FAT32 lesen

#include "bios.h"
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

// Zahlen lesen, niedrigstes Byte zuerst
static uint32_t get16(const uint8_t *p)
{
    return p[0] | p[1] << 8;
}

static uint32_t get32(const uint8_t *p)
{
    return get16(p) | get16(p + 2) << 16;
}

int fat_mount(struct volume *v, int dev, int partition)
{
    v->cluster_size = 0;
    sector_dev = -1;                // könnte ein neues Medium sein
    if (partition < 0 || partition > 3) return -1;

    // MBR: Eintrag der Partition lesen
    if (load_sector(dev, 0) != 0) return -1;
    if (get16(&sector[510]) != 0xAA55) return -1;
    const uint8_t *entry = &sector[446 + 16 * partition];
    uint8_t type = entry[4];
    if (type != 0x0B && type != 0x0C) return -1;    // FAT32
    uint32_t part = get32(&entry[8]);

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

// 13 Zeichen eines Teils nach name übertragen, nr zählt ab 1
static void lfn_part(char *name, int nr, const uint8_t *e)
{
    static const uint8_t offset[13] = {
        1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30
    };
    int pos = (nr - 1) * 13;
    for (int i = 0; i < 13 && pos < FAT_NAME_SIZE - 1; i++) {
        uint32_t u = get16(&e[offset[i]]);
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
        if (e[0] == 0xE5) {             // gelöscht
            left = -1;
            continue;
        }
        if ((e[11] & 0x3F) == ATTR_LFN) {
            int nr = e[0] & 0x1F;
            if (e[0] & 0x40) {          // letzter Teil, hier geht es los
                left = nr >= 1 && nr <= 20 ? nr : -1;
                sum = e[13];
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
        if (left != 0 || lfn_checksum(e) != sum)
            copy_short(f->name, e, e[12]);      // kein gültiger langer Name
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

uint32_t fat_free(const struct volume *v)
{
    // meist steht die Zahl schon fertig im FSInfo-Block
    if (load_sector(v->dev, v->info_block) == 0
        && get32(&sector[0]) == 0x41615252
        && get32(&sector[484]) == 0x61417272
        && get32(&sector[488]) <= v->cluster_count)
        return get32(&sector[488]);

    // sonst die Nullen in der FAT zählen
    uint32_t count = 0;
    for (uint32_t c = 0; c < v->cluster_count + 2; c++) {
        if (c % 128 == 0
            && load_sector(v->dev, v->fat_start + c / 128) != 0)
            return count;
        if (c >= 2 && (get32(&sector[c % 128 * 4]) & 0x0FFFFFFF) == 0)
            count++;
    }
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
