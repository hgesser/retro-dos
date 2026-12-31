// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// keyfile.c: ssh reads keys in the format of OpenSSH, too. Dropbear itself would first
// want to have them converted

#include "includes.h"
#include "dbutil.h"
#include "keyfile.h"
#include "keyimport.h"
#include "runopts.h"

int __real_readhostkey(const char *name, sign_key *key, enum signkey_type *type);
int __wrap_readhostkey(const char *name, sign_key *key, enum signkey_type *type);

static int is_openssh(FILE *f)
{
    char start[11] = "";
    fread(start, 1, 10, f);
    fclose(f);
    return strcmp(start, "-----BEGIN") == 0;
}

int __wrap_readhostkey(const char *name, sign_key *key, enum signkey_type *type)
{
    // Without the usual one, the others that ssh-keygen can create
    static const char *const others[] = { "~/.ssh/id_ecdsa", "~/.ssh/id_rsa" };
    char *usual = expand_homedir_path(DROPBEAR_DEFAULT_CLI_AUTHKEY), *other = 0;
    FILE *f = fopen(name, "rb");
    for (unsigned i = 0; !f && strcmp(name, usual) == 0 && i < 2; i++) {
        m_free(other);
        other = expand_homedir_path(others[i]);
        f = fopen(other, "rb");
        if (f) name = other;
    }
    m_free(usual);

    int result = DROPBEAR_FAILURE;
    if (f && !is_openssh(f)) {
        result = __real_readhostkey(name, key, type);
    } else if (f) {
        sign_key *new = import_read(name, 0, KEYFILE_OPENSSH);
        if (new) {
            *type = new->type;
            *key = *new;
            m_free(new);
            result = DROPBEAR_SUCCESS;
        }
    }
    m_free(other);
    return result;
}

// ---- For ssh-keygen and sshd ----

char *dos_name(const char *file)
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

void make_directory(const char *file)
{
    char *path = m_strdup(file), *end = strrchr(path, '\\');
    if (end && end != path) {
        *end = 0;
        mkdir(path, S_IRWXU);
    }
    m_free(path);
}

void show_fingerprint(const unsigned char *data, unsigned size, const char *name)
{
    char *print = sign_key_fingerprint(data, size);
    printf("%s %s\n", print, name);
    m_free(print);
}

void show_key(sign_key *key)
{
    buffer *b = buf_new(MAX_PUBKEY_SIZE);
    buf_put_pub_key(b, key, key->type);
    buf_setpos(b, 4);
    show_fingerprint(buf_getptr(b, b->len - 4), b->len - 4,
                     signkey_name_from_type(key->type, 0));
    buf_free(b);
}
