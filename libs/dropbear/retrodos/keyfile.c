// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// keyfile.c: ssh reads keys in the format of OpenSSH, too. Dropbear itself would first
// want to have them converted

#include "includes.h"
#include "dbutil.h"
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
