// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// ssh-keygen: create a key of your own to log in with ssh and scp instead of a password.
// Options and files are the same as those of OpenSSH, the keys come from Dropbear

#include "includes.h"
#include "algo.h"
#include "crypto_desc.h"
#include "dbrandom.h"
#include "dbutil.h"
#include "ecdsa.h"
#include "gened25519.h"
#include "genrsa.h"
#include "keyimport.h"
#include "signkey.h"
#include <libintl.h>

#define LINE_SIZE 8192                  // as in known_hosts

static const struct {
    const char *name, *file;
    int usual, smallest, largest;       // bits
} types[] = {
    { "ed25519", "~/.ssh/id_ed25519", 256,  256,  256  },
    { "ecdsa",   "~/.ssh/id_ecdsa",   256,  256,  521  },
    { "rsa",     "~/.ssh/id_rsa",     3072, 1024, 4096 },
};
#define TYPES (int)(sizeof types / sizeof *types)

static int usage(void)
{
    printf(_("Creates a key to log in on other computers without a password\n\n"
             "ssh-keygen [-t type] [-b bits] [-C comment] [-f file]\n"
             "ssh-keygen -y [-f file]    show the public key\n"
             "ssh-keygen -l [-f file]    show the fingerprint\n"
             "ssh-keygen -R host         forget the key of a server\n\n"
             "Types: ed25519 (usual), ecdsa, rsa\n"));
    return 2;
}

// The path as DOS writes it, valid until the end
static char *dos_name(const char *file)
{
    char *home = expand_homedir_path(file), *name = m_malloc(FILENAME_MAX);
    size_t n = 0;
    for (const char *s = unix_path(home); *s && n < FILENAME_MAX - 1; s++) {
        char c = *s == '/' ? '\\' : *s;
        if (c != '\\' || n == 0 || name[n - 1] != '\\') name[n++] = c;
    }
    name[n] = 0;
    m_free(home);
    return name;
}

static int failed(const char *file, const char *why)
{
    fprintf(stderr, "ssh-keygen: %s: %s\n", file, why);
    return 1;
}

static int bad_key(const char *file)
{
    return failed(file, _("no key that can be used"));
}

// ---- Create ----

static sign_key *create(int type, int bits)
{
    sign_key *key = new_sign_key();
    if (type == 0) {
        key->type = DROPBEAR_SIGNKEY_ED25519;
        key->ed25519key = gen_ed25519_priv_key(bits);
    } else if (type == 1) {
        ecc_key *ecc = gen_ecdsa_priv_key(bits);
        key->type = ecdsa_signkey_type(ecc);
        *signkey_key_ptr(key, key->type) = ecc;
    } else {
        key->type = DROPBEAR_SIGNKEY_RSA;
        key->rsakey = gen_rsa_priv_key(bits);
    }
    return key;
}

static int write_public(FILE *f, sign_key *key, const char *comment)
{
    buffer *b = buf_new(MAX_PUBKEY_SIZE);
    unsigned char text[MAX_PUBKEY_SIZE * 2];
    unsigned long size = sizeof text;
    buf_put_pub_key(b, key, key->type);
    buf_setpos(b, 4);
    base64_encode(buf_getptr(b, b->len - 4), b->len - 4, text, &size);
    buf_free(b);
    return fprintf(f, "%s %s%s%s\n", signkey_name_from_type(key->type, 0), (char *)text,
                   *comment ? " " : "", comment) > 0;
}

static void show_fingerprint(const unsigned char *data, unsigned size, const char *name)
{
    char *print = sign_key_fingerprint(data, size);
    printf("%s %s\n", print, name);
    m_free(print);
}

static void show_key(sign_key *key)
{
    buffer *b = buf_new(MAX_PUBKEY_SIZE);
    buf_put_pub_key(b, key, key->type);
    buf_setpos(b, 4);
    show_fingerprint(buf_getptr(b, b->len - 4), b->len - 4,
                     signkey_name_from_type(key->type, 0));
    buf_free(b);
}

// The directory of a file has to exist. An error shows when the file is written
static void make_directory(const char *file)
{
    char *path = m_strdup(file), *end = strrchr(path, '\\');
    if (end && end != path) {
        *end = 0;
        mkdir(path, S_IRWXU);
    }
    m_free(path);
}

static int confirm(const char *file)
{
    char answer[16] = "";
    printf(_("%s already exists. Replace it (y/n)? "), file);
    fflush(stdout);
    if (!fgets(answer, sizeof answer, stdin)) return 0;
    return tolower(answer[0]) == *_("y");
}

static int create_files(int type, int bits, const char *file, const char *comment)
{
    size_t size = strlen(file) + sizeof ".pub";
    char *public = m_malloc(size);
    snprintf(public, size, "%s.pub", file);
    if (access(file, F_OK) == 0 && !confirm(file)) return 1;
    // Do not lose an old key before the new one exists
    printf(_("Creating a key ...\n"));
    fflush(stdout);
    sign_key *key = create(type, bits);
    make_directory(file);
    if (access(file, F_OK) == 0 && unlink(file) != 0) return failed(file, strerror(errno));
    if (!import_write(file, key, 0, KEYFILE_OPENSSH)) return 1;
    FILE *f = fopen(public, "wb");
    if (!f) return failed(public, strerror(errno));
    int ok = write_public(f, key, comment);
    if (fclose(f) != 0 || !ok) return failed(public, strerror(errno));

    printf(_("Private key: %s (never give it to anybody)\nPublic key:  %s\n"), file, public);
    show_key(key);
    printf(_("\nThe server needs the public key. This puts it there:\n"));
    printf("type %s | ssh USER@HOST \"mkdir -p .ssh; cat >> .ssh/authorized_keys\"\n",
           public);
    if (toupper(file[0]) == 'A' && file[1] == ':')
        printf(_("\nDrive A: forgets the key when the power goes off. To keep it, first set\n"
                 "HOME to another drive, for example with: set HOME=d:\\\n"));
    return 0;
}

// ---- Show ----

// Also the first key in a file with public ones
static int show_public_file(const char *file, FILE *f)
{
    static char line[LINE_SIZE];
    static unsigned char data[LINE_SIZE];
    while (fgets(line, sizeof line, f)) {
        char *type = strtok(line, " \t\r\n"), *text = strtok(0, " \t\r\n");
        // A name of a server can be in front of it
        if (type && text && signkey_type_from_name(text, strlen(text)) != DROPBEAR_SIGNKEY_NONE)
            type = text, text = strtok(0, " \t\r\n");
        unsigned long size = sizeof data;
        if (!type || !text
            || signkey_type_from_name(type, strlen(type)) == DROPBEAR_SIGNKEY_NONE
            || base64_decode((unsigned char *)text, strlen(text), data, &size) != CRYPT_OK)
            continue;
        show_fingerprint(data, size, type);
        return 0;
    }
    return bad_key(file);
}

static int show(const char *file, int only_fingerprint)
{
    char start[11] = "";
    FILE *f = fopen(file, "rb");
    if (!f) return failed(file, strerror(errno));
    fread(start, 1, 10, f);
    rewind(f);
    int private = strcmp(start, "-----BEGIN") == 0, result = 0;
    if (!private && only_fingerprint) result = show_public_file(file, f);
    fclose(f);
    if (!private) return only_fingerprint ? result : bad_key(file);

    sign_key *key = import_read(file, 0, KEYFILE_OPENSSH);
    if (!key) return bad_key(file);
    if (only_fingerprint) show_key(key);
    else                  write_public(stdout, key, "");
    return 0;
}

// ---- Forget a server ----

static int forget(const char *host)
{
    static char line[LINE_SIZE];
    char *name = dos_name("~/.ssh/known_hosts"), *text = 0;
    size_t used = 0, length = strlen(host);
    int found = 0;
    FILE *f = fopen(name, "rb");
    if (!f) return failed(name, strerror(errno));
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, host, length) == 0 && line[length] == ' ') {
            found++;
            continue;
        }
        size_t n = strlen(line);
        text = m_realloc(text, used + n + 1);
        memcpy(text + used, line, n);
        used += n;
    }
    fclose(f);
    if (!found) return failed(host, _("there is no key of this server"));
    f = fopen(name, "wb");
    if (!f) return failed(name, strerror(errno));
    int ok = used == 0 || fwrite(text, 1, used, f) == used;
    if (fclose(f) != 0 || !ok) return failed(name, strerror(errno));
    printf(_("The key of %s is forgotten\n"), host);
    return 0;
}

int main(int argc, char **argv)
{
    const char *file = 0, *comment = 0, *host = 0;
    int type = 0, bits = 0, what = 0;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] != '-' || !a[1]) return usage();
        if (strchr("lyq", a[1]) && !a[2]) {
            if (a[1] != 'q') what = a[1];
            continue;
        }
        if (!strchr("tbCfRN", a[1])) return usage();
        const char *value = a[2] ? a + 2 : i + 1 < argc ? argv[++i] : 0;
        if (!value) return usage();
        switch (a[1]) {
            case 't':
                for (type = 0; type < TYPES && strcmp(value, types[type].name) != 0; type++)
                    ;
                if (type == TYPES) return usage();
                break;
            case 'b': bits = atoi(value); if (bits <= 0) return usage(); break;
            case 'C': comment = value; break;
            case 'f': file = value;    break;
            case 'R': host = value;    break;
            case 'N':
                if (!*value) break;
                fprintf(stderr, _("ssh-keygen: a password for the key is not possible\n"));
                return 1;
        }
    }
    if (host) return forget(host);
    crypto_init();
    char *path = dos_name(file ? file : types[type].file);
    if (what) return show(path, what == 'l');

    if (!bits) bits = types[type].usual;
    if (bits < types[type].smallest || bits > types[type].largest || (type == 2 && bits % 8)
        || (type == 1 && bits != 256 && bits != 384 && bits != 521)) {
        fprintf(stderr, _("ssh-keygen: this type cannot have %d bits\n"), bits);
        return 1;
    }
    if (!comment) comment = getenv("USER");
    seedrandom();
    return create_files(type, bits, path, comment ? comment : "retro-dos");
}
