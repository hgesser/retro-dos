// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sshd: work in the running session from another computer, over an encrypted connection.
// It is a service, "service 22 sshd" starts it for each visitor on the second core. The
// server comes from Dropbear, see libs/dropbear. It also copies files

#include "includes.h"
#include "bdos.h"
#include "crypto_desc.h"
#include "dbrandom.h"
#include "dbutil.h"
#include "devices.h"
#include <netname.h>
#include "gened25519.h"
#include "../../libs/dropbear/retrodos/keyfile.h"
#include "keyimport.h"
#include "../../libs/dropbear/retrodos/server.h"
#include <libintl.h>
#include "timezone.h"

#define KEY_FILE     "~/.ssh/ssh_host_ed25519_key"
#define VISITOR_FILE "~/.ssh/authorized_keys"

static int port;                        // of the service, 0 = started by hand

static int failed(const char *what, const char *why)
{
    // In dmesg the name is there anyway
    fprintf(stderr, "%s%s: %s\n", port ? "" : "sshd: ", what, why);
    return 1;
}

// The key by which others recognize this computer. 0 = OK
static int create_key(const char *file)
{
    sign_key *key = new_sign_key();
    seedrandom();
    key->type = DROPBEAR_SIGNKEY_ED25519;
    key->ed25519key = gen_ed25519_priv_key(256);
    make_directory(file);
    if (!import_write(file, key, 0, KEYFILE_OPENSSH)) return failed(file, strerror(errno));
    printf(_("New key of this computer: %s\n"), file);
    fflush(stdout);
    sign_key_free(key);
    return 0;
}

static int count_visitors(const char *file)
{
    static char line[8192];
    int n = 0;
    FILE *f = fopen(file, "r");
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        const char *s = line + strspn(line, " \t");
        if (*s != '#' && *s != '\r' && *s != '\n' && *s) n++;
    }
    fclose(f);
    return n;
}

// Started by hand: prepare everything and tell what is missing
static int prepare(const char *key_file)
{
    const char *visitors = dos_name(VISITOR_FILE);
    sign_key *key = import_read(key_file, 0, KEYFILE_OPENSSH);
    if (!key) return failed(key_file, _("no key that can be used"));
    printf(_("This computer has the key:\n"));
    show_key(key);
    int n = count_visitors(visitors);
    printf(_("\nKeys that may log in: %d, in %s\n"), n, visitors);
    if (n == 0) printf(_("The file needs the public keys of the other computers, one in each "
                         "line.\nFor example, fetch one with:\nscp USER@HOST:.ssh/id_ed25519.pub "
                         "%s\n"), visitors);
    if (toupper(key_file[0]) == 'A' && key_file[1] == ':')
        printf(_("\nDrive A: forgets the keys when the power goes off. To keep them, first set\n"
                 "HOME to another drive, for example with: set HOME=d:\\\n"));
    printf(_("\nThis starts the server: service 22 sshd\n"));
    return 0;
}

// Somebody on this computer would see a picture of himself in himself, and every key would
// arrive again and again
static int is_here(const uint8_t *ip)
{
    struct net_info n;
    if (ip[0] == 127) return 1;
    for (int i = 0; bdos_call2(0x10A, i, (uint64_t)&n) == 0; i++)
        if (memcmp(n.ip, ip, 4) == 0) return 1;
    return 0;
}

static int serve(const char *key_file)
{
    int listener = (int)bdos_call(0x117, port);
    if (listener < 0) return failed("listen", net_message(listener));
    struct tcp_accept a = { .socket = listener, .timeout = 1000 };
    int tcp = (int)bdos_call(0x118, (uint64_t)&a);
    if (tcp < 0) return 0;              // has gone already
    struct tcp_info t = { .socket = tcp };
    bdos_call(0x119, (uint64_t)&t);
    if (is_here(t.ip)) {
        fprintf(stderr, _("The session cannot be shown to itself\n"));
        return 1;
    }
    timezone_read("sshd");
    server_run(tcp, key_file);
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        printf(_("Lets others work in the running session with ssh, and copy files with scp\n\n"
                 "service 22 sshd        start the server\n"
                 "service 22 off         and end it\n"
                 "sshd                   show the keys\n"));
        return 2;
    }
    char *key_file = dos_name(KEY_FILE);
    port = (int)bdos_call(0x128, 0);
    crypto_init();
    if (access(key_file, F_OK) != 0 && create_key(key_file) != 0) return 1;
    return port ? serve(key_file) : prepare(key_file);
}
