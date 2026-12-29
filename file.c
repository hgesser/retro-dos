// Retro-DOS
// file.c: geöffnete Dateien

#include "bios.h"
#include "file.h"
#include "path.h"

#define FIRST_FILE 3            // davor: Tastatur, Bildschirm, Fehler
#define MAX_FILES  20

static struct open_file {
    int                  used;
    unsigned             owner;     // Ebene des Programms, siehe exec.c
    const struct volume *volume;
    struct fat_cursor    cursor;
    uint32_t             pos;       // hier geht es weiter
} files[MAX_FILES];

static struct open_file *get_file(int handle)
{
    int i = handle - FIRST_FILE;
    if (i < 0 || i >= MAX_FILES || !files[i].used) return 0;
    return &files[i];
}

int file_open(const char *path, int mode)
{
    struct location l;
    struct fat_entry e;

    if (mode != OPEN_READ) return ERR_ACCESS;       // Schreiben folgt noch
    int r = path_find(path, &l, &e);
    if (r != 0) return r;
    if (e.attr & ATTR_DIR) return ERR_ACCESS;

    for (int i = 0; i < MAX_FILES; i++) {
        struct open_file *f = &files[i];
        if (f->used) continue;
        f->used   = 1;
        f->owner  = exec_level();
        f->volume = l.volume;
        f->pos    = 0;
        fat_open(&f->cursor, &e);
        return i + FIRST_FILE;
    }
    return ERR_TOO_MANY;
}

int file_close(int handle)
{
    if (handle >= 0 && handle < FIRST_FILE) return 0;
    struct open_file *f = get_file(handle);
    if (!f) return ERR_HANDLE;
    f->used = 0;
    return 0;
}

void file_close_all(unsigned owner)
{
    for (int i = 0; i < MAX_FILES; i++)
        if (files[i].used && files[i].owner == owner)
            files[i].used = 0;
}

// Tastatur: liefert ganze Zeilen mit \r\n am Ende. Was nicht in den
// Puffer des Programms passt, kommt beim nächsten Aufruf
static int64_t read_console(char *buf, uint64_t n)
{
    static uint8_t line[2 + 128 + 2];
    static unsigned pos = 0, len = 0;

    if (n == 0) return 0;
    if (pos == len) {
        line[0] = 128;
        read_line(line);
        len = line[1];
        line[2 + len++] = '\r';
        line[2 + len++] = '\n';
        pos = 0;
    }
    uint64_t done = 0;
    while (done < n && pos < len)
        buf[done++] = line[2 + pos++];
    return done;
}

int64_t file_read(int handle, void *buf, uint64_t n)
{
    if (handle == HANDLE_IN) return read_console(buf, n);

    struct open_file *f = get_file(handle);
    if (!f) return ERR_HANDLE;
    int64_t done = fat_read_at(f->volume, &f->cursor, f->pos, buf, n);
    if (done > 0) f->pos += done;
    return done;
}

int64_t file_write(int handle, const void *buf, uint64_t n)
{
    if (handle == HANDLE_OUT || handle == HANDLE_ERR) {
        const char *s = buf;
        for (uint64_t i = 0; i < n; i++)
            bios.conout(s[i]);
        return n;
    }
    return get_file(handle) ? ERR_ACCESS : ERR_HANDLE;
}

int64_t file_seek(int handle, int64_t offset, int from)
{
    struct open_file *f = get_file(handle);
    if (!f) return ERR_HANDLE;

    int64_t pos = offset;
    if (from == SEEK_FROM_POS) pos += f->pos;
    else if (from == SEEK_FROM_END) pos += f->cursor.size;
    else if (from != SEEK_FROM_START) return ERR_SEEK;

    if (pos < 0 || pos > 0xFFFFFFFF) return ERR_SEEK;
    f->pos = pos;
    return pos;
}
