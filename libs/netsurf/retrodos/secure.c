// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// secure.c: encryption for https with Mbed TLS (libs/mbedtls), see also tools/wget/tls.c

#include <libintl.h>
#include <netname.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"
#include "secure.h"

#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "psa/crypto.h"
#include "utils/errors.h"
#include "netsurf/ssl_certs.h"

#define CERTIFICATES NET_CONFIG "ssl\\cert.pem"
#define FILE_LIMIT   (4 << 20)

struct secure {
    mbedtls_ssl_context ssl;
    int  socket;
    int  error;                         // of the BDOS
    bool finished;                      // with the handshake
    struct cert_chain chain;
};

static mbedtls_x509_crt   authorities;
static mbedtls_ssl_config configs[2][2];        // [check][old]
static bool               configured[2][2], started, loaded;

// ---- Between Mbed TLS and TCP ----

static int send_tcp(void *context, const unsigned char *data, size_t size)
{
    struct secure *s = context;
    struct tcp_info info = { .socket = s->socket };
    s->error = (int)bdos_call(0x119, (uint64_t)&info);
    if (s->error == 0) s->error = info.error;
    if (s->error != 0) return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
    if (info.room == 0) return MBEDTLS_ERR_SSL_WANT_WRITE;
    if (size > info.room) size = info.room;
    struct tcp_data d = { .socket = s->socket, .size = size, .data = (void *)data };
    int r = (int)bdos_call(0x113, (uint64_t)&d);
    if (r == ERR_NO_ANSWER) return MBEDTLS_ERR_SSL_WANT_WRITE;
    s->error = r;
    return r == 0 ? (int)size : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

static int receive_tcp(void *context, unsigned char *data, size_t room)
{
    struct secure *s = context;
    struct tcp_data d = { .socket = s->socket, .size = room, .data = data };
    int r = (int)bdos_call(0x114, (uint64_t)&d);
    if (r == ERR_NO_ANSWER) return MBEDTLS_ERR_SSL_WANT_READ;
    s->error = r;
    return r == 0 ? (int)d.size : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

// ---- Certificates ----

static ssl_cert_err certificate_error(const mbedtls_x509_crt *certificate, int depth,
                                      uint32_t flags)
{
    if (flags == 0) return SSL_CERT_ERR_OK;
    if (flags & MBEDTLS_X509_BADCERT_CN_MISMATCH) return SSL_CERT_ERR_HOSTNAME_MISMATCH;
    if (flags & MBEDTLS_X509_BADCERT_FUTURE)      return SSL_CERT_ERR_TOO_YOUNG;
    if (flags & MBEDTLS_X509_BADCERT_EXPIRED)     return SSL_CERT_ERR_TOO_OLD;
    if (flags & MBEDTLS_X509_BADCERT_REVOKED)     return SSL_CERT_ERR_REVOKED;
    if (flags & MBEDTLS_X509_BADCERT_NOT_TRUSTED) {
        if (certificate->issuer_raw.len != certificate->subject_raw.len
            || memcmp(certificate->issuer_raw.p, certificate->subject_raw.p,
                      certificate->subject_raw.len) != 0) return SSL_CERT_ERR_BAD_ISSUER;
        return depth ? SSL_CERT_ERR_CHAIN_SELF_SIGNED : SSL_CERT_ERR_SELF_SIGNED;
    }
    return SSL_CERT_ERR_UNKNOWN;
}

// Mbed TLS calls this for every certificate, the one of the server is the last. Only
// looks, the result stays the same
static int look_at(void *context, mbedtls_x509_crt *certificate, int depth, uint32_t *flags)
{
    struct secure *s = context;
    if (depth < 0 || depth >= MAX_CERT_DEPTH) return 0;
    while (s->chain.depth <= (size_t)depth)
        s->chain.certs[s->chain.depth++].err = SSL_CERT_ERR_CERT_MISSING;
    free(s->chain.certs[depth].der);
    s->chain.certs[depth].der = malloc(certificate->raw.len);
    s->chain.certs[depth].der_length = 0;
    if (!s->chain.certs[depth].der) return 0;
    memcpy(s->chain.certs[depth].der, certificate->raw.p, certificate->raw.len);
    s->chain.certs[depth].der_length = certificate->raw.len;
    s->chain.certs[depth].err = certificate_error(certificate, depth, *flags);
    return 0;
}

const struct cert_chain *secure_chain(const struct secure *s)
{
    return s->chain.depth ? &s->chain : 0;
}

static bool load_authorities(void)
{
    if (loaded) return true;
    FILE *f = fopen(CERTIFICATES, "rb");
    long size = 0;
    unsigned char *text = 0;
    if (f && fseek(f, 0, SEEK_END) == 0) size = ftell(f);
    if (size > 0 && size <= FILE_LIMIT) text = malloc(size + 1);
    bool ok = text && fseek(f, 0, SEEK_SET) == 0
              && fread(text, 1, size, f) == (size_t)size;
    if (f) fclose(f);
    // The result is the number of those it does not understand. That does not matter as
    // long as there are others
    if (ok) {
        text[size] = 0;                 // must be part of the size here
        ok = mbedtls_x509_crt_parse(&authorities, text, size + 1) >= 0
             && authorities.raw.len > 0;
    }
    free(text);
    if (!ok) {
        mbedtls_x509_crt_free(&authorities);
        mbedtls_x509_crt_init(&authorities);
    }
    return loaded = ok;
}

// ---- Connections ----

static int configure(bool check, bool old)
{
    if (!started) {
        if (psa_crypto_init() != PSA_SUCCESS) return SECURE_NO_RANDOM;
        mbedtls_x509_crt_init(&authorities);
        started = true;
    }
    if (check && !load_authorities()) return SECURE_NO_FILE;
    if (configured[check][old]) return 0;
    mbedtls_ssl_config *config = &configs[check][old];
    mbedtls_ssl_config_init(config);
    if (mbedtls_ssl_config_defaults(config, MBEDTLS_SSL_IS_CLIENT,
                                    MBEDTLS_SSL_TRANSPORT_STREAM,
                                    MBEDTLS_SSL_PRESET_DEFAULT) != 0) {
        mbedtls_ssl_config_free(config);
        return SECURE_MEMORY;
    }
    mbedtls_ssl_conf_authmode(config, check ? MBEDTLS_SSL_VERIFY_REQUIRED
                                            : MBEDTLS_SSL_VERIFY_NONE);
    mbedtls_ssl_conf_ca_chain(config, &authorities, 0);
    if (old) mbedtls_ssl_conf_max_tls_version(config, MBEDTLS_SSL_VERSION_TLS1_2);
    configured[check][old] = true;
    return 0;
}

struct secure *secure_open(int socket, const char *host, bool check, bool old, int *result)
{
    *result = configure(check, old);
    if (*result != 0) return 0;
    *result = SECURE_MEMORY;
    struct secure *s = calloc(1, sizeof *s);
    if (!s) return 0;
    s->socket = socket;
    mbedtls_ssl_init(&s->ssl);
    if (mbedtls_ssl_setup(&s->ssl, &configs[check][old]) != 0
        || mbedtls_ssl_set_hostname(&s->ssl, host) != 0) {
        secure_close(s);
        return 0;
    }
    mbedtls_ssl_set_verify(&s->ssl, look_at, s);
    mbedtls_ssl_set_bio(&s->ssl, s, send_tcp, receive_tcp, 0);
    *result = 0;
    return s;
}

static int translate(const struct secure *s, int result)
{
    switch (result) {
        case MBEDTLS_ERR_SSL_WANT_READ:
        case MBEDTLS_ERR_SSL_WANT_WRITE:
        case MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET: return SECURE_WAIT;
        case MBEDTLS_ERR_X509_CERT_VERIFY_FAILED:         return SECURE_CERTIFICATE;
        case MBEDTLS_ERR_SSL_INVALID_MAC:                 return SECURE_DAMAGED;
    }
    if (s->error != 0) return s->error;
    return result == MBEDTLS_ERR_SSL_CONN_EOF ? ERR_BROKEN : SECURE_REFUSED;
}

int secure_handshake(struct secure *s)
{
    int r = mbedtls_ssl_handshake(&s->ssl);
    if (r == 0) s->finished = true;
    return r == 0 ? 0 : translate(s, r);
}

// After SECURE_WAIT it has to be called with the same data again
int secure_write(struct secure *s, const void *data, size_t size)
{
    int r = mbedtls_ssl_write(&s->ssl, data, size);
    return r >= 0 ? r : translate(s, r);
}

int secure_read(struct secure *s, void *data, size_t room)
{
    int r;
    do r = mbedtls_ssl_read(&s->ssl, data, room);
    while (r == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET);
    if (r == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return 0;
    return r > 0 ? r : translate(s, r == 0 ? MBEDTLS_ERR_SSL_CONN_EOF : r);
}

void secure_close(struct secure *s)
{
    if (!s) return;
    if (s->finished && s->error == 0) mbedtls_ssl_close_notify(&s->ssl);
    mbedtls_ssl_free(&s->ssl);
    for (size_t i = 0; i < s->chain.depth; i++) free(s->chain.certs[i].der);
    free(s);
}

void secure_quit(void)
{
    for (int i = 0; i < 4; i++) {
        if (configured[i / 2][i % 2]) mbedtls_ssl_config_free(&configs[i / 2][i % 2]);
        configured[i / 2][i % 2] = false;
    }
    if (loaded) mbedtls_x509_crt_free(&authorities);
    loaded = false;
}

const char *secure_message(int result)
{
    switch (result) {
        case SECURE_CERTIFICATE: return _("the certificate is not valid");
        case SECURE_REFUSED:     return _("the server refuses a secure connection");
        case SECURE_NO_RANDOM:
            return _("no encryption without random numbers from the hardware");
        case SECURE_NO_FILE:     return _("no certificates in a:\\dos\\etc\\ssl\\cert.pem");
        case SECURE_DAMAGED:     return _("the data was changed on the way");
        case SECURE_MEMORY:      return _("not enough memory");
        default:                 return 0;
    }
}
