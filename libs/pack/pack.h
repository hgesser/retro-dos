// Retro-DOS
// pack.h: gemeinsame Schnittstelle für gzip, bzip2 und xz
//
// Jedes Verfahren ist eine Tabelle vom Typ struct pack_format. Ein Programm
// enthält nur die Verfahren, deren Tabelle es benutzt

#pragma once
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#define PACK_OK       0
#define PACK_END      1         // Ende der gepackten Daten
#define PACK_DAMAGED -1         // Daten sind beschädigt
#define PACK_MEMORY  -2         // zu wenig Speicher
#define PACK_READ    -3         // Lesefehler
#define PACK_WRITE   -4         // Schreibfehler
#define PACK_FULL    -5         // Datenträger voll
#define PACK_SHORT   -6         // Daten hören mittendrin auf
#define PACK_BREAK   -7         // Strg-C
#define PACK_UNKNOWN -8         // Variante, die wir nicht können

const char *pack_error(int error);

// Angaben beim Packen, alles darf 0 sein
struct pack_info {
    int         level;          // 1 = schnell bis 9 = klein, 0 = üblich
    int64_t     size;           // Größe der Daten, wenn bekannt, sonst 0
    const char *name;           // nur gzip merkt sich Name und Zeit
    time_t      time;
};

// ---- Verfahren ----

// Beide Seiten wandern mit: in und out zeigen hinter das Erledigte
struct pack_stream {
    const uint8_t *in;
    size_t         in_left;
    uint8_t       *out;
    size_t         out_left;
    void          *state;       // gehört dem Verfahren
};

struct pack_format {
    const char *name;
    const char *suffix;         // ".gz"
    const char *tar_suffix;     // ".tgz"
    const char *magic;          // damit beginnen die Daten, 0 = ohne Kennung
    size_t      magic_size;
    int         level;          // übliche Stufe
    // Alle liefern PACK_... Mit finish = 1 kommen keine Daten mehr nach
    int  (*compress_start)(struct pack_stream *s, const struct pack_info *i);
    int  (*compress)(struct pack_stream *s, int finish);
    void (*compress_stop)(struct pack_stream *s);
    int  (*expand_start)(struct pack_stream *s);
    int  (*expand)(struct pack_stream *s, int finish);
    void (*expand_stop)(struct pack_stream *s);
};

extern const struct pack_format pack_gzip, pack_bzip2, pack_xz;
extern const struct pack_format pack_deflate;       // gzip ohne Kopf, für ZIP

// ---- Dateien ----

struct pack_file;

// Gepackt schreiben, format = 0 schreibt ungepackt. Das Ergebnis ist 0,
// wenn der Speicher nicht reicht
struct pack_file *pack_writer(int handle, const struct pack_format *format,
                              const struct pack_info *info);
int      pack_write(struct pack_file *p, const void *data, size_t n);

// Lesen und entpacken. formats ist eine Liste mit 0 am Ende, das passende
// Verfahren wird an der Kennung erkannt. Passt keines: ungepackt
struct pack_file *pack_reader(int handle,
                              const struct pack_format *const *formats);
// Dasselbe mit festem Verfahren (0 = keines) und nur für limit Bytes
struct pack_file *pack_reader_part(int handle, const struct pack_format *format,
                                   int64_t limit);
int64_t  pack_read(struct pack_file *p, void *data, size_t n);  // 0 = Ende
const struct pack_format *pack_format_of(const struct pack_file *p);

// Bytes in der gepackten Datei bisher
int64_t  pack_bytes(const struct pack_file *p);
// Rest schreiben und aufräumen, das Handle bleibt offen
int      pack_finish(struct pack_file *p);

// Strg-C selbst behandeln, damit keine halben Dateien liegen bleiben
void     pack_catch_break(void);
int      pack_break(void);              // 1 = wurde gedrückt

// ---- Hauptprogramm von gzip, bzip2 und xz ----

int pack_main(int argc, char **argv, const struct pack_format *format);
