// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// tls.c: encryption for a TCP connection, with Mbed TLS (libs/mbedtls)
//
// The server shows a certificate for its name. It is signed by an authority, whose
// own certificate has to be in the file CERTIFICATES. Otherwise somebody in between
// could pretend to be the server

#include <libintl.h>
#include <netname.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "bdos.h"
#include "stream.h"
#include "tls.h"

#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "psa/crypto.h"

#define CERTIFICATES NET_CONFIG "ssl\\cert.pem"
#define FILE_LIMIT   (4 << 20)

static mbedtls_ssl_context ssl;
static mbedtls_ssl_config  config;
static mbedtls_x509_crt    authorities;
static int tcp;                         // socket
static int tcp_error;                   // of the BDOS

static int error(const char *text)
{
    fprintf(stderr, "wget: %s\n", text);
    return -1;
}

// ---- Between Mbed TLS and TCP ----

static int send_tcp(void *context, const unsigned char *data, size_t size)
{
    (void)context;
    struct tcp_data d = { .socket = tcp, .size = size, .timeout = DATA_TIMEOUT,
                          .data = (void *)data };
    tcp_error = (int)bdos_call(0x113, (uint64_t)&d);
    return tcp_error == 0 ? (int)size : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

static int receive_tcp(void *context, unsigned char *data, size_t room)
{
    (void)context;
    struct tcp_data d = { .socket = tcp, .size = room, .timeout = DATA_TIMEOUT,
                          .data = data };
    tcp_error = (int)bdos_call(0x114, (uint64_t)&d);
    return tcp_error == 0 ? (int)d.size : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

// ---- Errors ----

static int certificate_error(void)
{
    uint32_t flags = mbedtls_ssl_get_verify_result(&ssl);
    if (flags & MBEDTLS_X509_BADCERT_CN_MISMATCH)
        return error(_("the certificate belongs to another server"));
    if (flags & (MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE))
        return error(_("the certificate is not valid today, is the clock right? See ntpdate"));
    if (flags & MBEDTLS_X509_BADCERT_NOT_TRUSTED)
        return error(_("the certificate does not come from an authority we trust"));
    return error(_("the certificate is not valid"));
}

static int failed(int result)
{
    if (tcp_error != 0) return stream_error(tcp_error);
    if (result == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) return certificate_error();
    if (result == MBEDTLS_ERR_SSL_CONN_EOF) return stream_error(ERR_BROKEN);
    if (result == MBEDTLS_ERR_SSL_INVALID_MAC)
        return error(_("the data was changed on the way"));
    if (result == MBEDTLS_ERR_SSL_INVALID_RECORD)
        return error(_("the answer is not encrypted, is the port right?"));
    if (result == MBEDTLS_ERR_SSL_FATAL_ALERT_MESSAGE)
        return error(_("the server refuses a secure connection"));
    fprintf(stderr, _("wget: no secure connection possible, error %d\n"), result);
    return -1;
}

// ---- Start ----

static int load_authorities(void)
{
    FILE *f = fopen(CERTIFICATES, "rb");
    long size = 0;
    unsigned char *text = 0;
    if (f && fseek(f, 0, SEEK_END) == 0) size = ftell(f);
    if (size > 0 && size <= FILE_LIMIT) text = malloc(size + 1);
    int ok = text && fseek(f, 0, SEEK_SET) == 0
             && fread(text, 1, size, f) == (size_t)size;
    if (f) fclose(f);
    // The result is the number of those it does not understand. That does not
    // matter as long as there are others
    if (ok) {
        text[size] = 0;                 // must be part of the size here
        ok = mbedtls_x509_crt_parse(&authorities, text, size + 1) >= 0
             && authorities.raw.len > 0;
    }
    free(text);
    if (!ok) fprintf(stderr, _("wget: no certificates in %s\n"), CERTIFICATES);
    return ok;
}

// Certificates are valid for some time, in UTC. Our clock has local time, but these
// few hours do not matter. Only needed once, also when the server sends us elsewhere
static int start(int check)
{
    static int done;
    if (done) return 1;
    mbedtls_ssl_config_init(&config);
    mbedtls_x509_crt_init(&authorities);
    if (psa_crypto_init() != PSA_SUCCESS) {
        error(_("no encryption without random numbers from the hardware"));
        return 0;
    }
    if (check && !load_authorities()) return 0;
    int r = mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_CLIENT,
                                        MBEDTLS_SSL_TRANSPORT_STREAM,
                                        MBEDTLS_SSL_PRESET_DEFAULT);
    if (r != 0) {
        failed(r);
        return 0;
    }
    mbedtls_ssl_conf_authmode(&config, check ? MBEDTLS_SSL_VERIFY_REQUIRED
                                             : MBEDTLS_SSL_VERIFY_NONE);
    mbedtls_ssl_conf_ca_chain(&config, &authorities, 0);
    done = 1;
    return 1;
}

int tls_open(int socket, const char *host, int check)
{
    tcp = socket;
    tcp_error = 0;
    mbedtls_ssl_init(&ssl);
    if (!start(check)) return -1;
    int r = mbedtls_ssl_setup(&ssl, &config);
    if (r == 0) r = mbedtls_ssl_set_hostname(&ssl, host);
    if (r == 0) {
        mbedtls_ssl_set_bio(&ssl, 0, send_tcp, receive_tcp, 0);
        do r = mbedtls_ssl_handshake(&ssl);
        while (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE);
    }
    return r == 0 ? 0 : failed(r);
}

// ---- Data ----

int tls_write(const void *data, unsigned size)
{
    const unsigned char *from = data;
    while (size > 0) {
        int r = mbedtls_ssl_write(&ssl, from, size);
        if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE)
            continue;
        if (r < 0) return failed(r);
        from += r;
        size -= r;
    }
    return 0;
}

// The end is encrypted, too. If the connection just stops, somebody may have cut it
// off, and that is an error
int tls_read(void *data, unsigned room)
{
    for (;;) {
        int r = mbedtls_ssl_read(&ssl, data, room);
        if (r == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return 0;
        if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE
            || r == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET) continue;
        return r > 0 ? r : failed(r == 0 ? MBEDTLS_ERR_SSL_CONN_EOF : r);
    }
}

void tls_close(void)
{
    if (tcp_error == 0) mbedtls_ssl_close_notify(&ssl);
    mbedtls_ssl_free(&ssl);
}
