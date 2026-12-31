// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// server.c: what somebody can do who has logged in. svr-chansession.c of Dropbear would
// start a program for each of them. Here everybody gets the session that is running

#include "includes.h"
#include "algo.h"
#include "auth.h"
#include "channel.h"
#include "chansession.h"
#include "crypto_desc.h"
#include "dbrandom.h"
#include "dbutil.h"
#include "runopts.h"
#include "session.h"
#include "mirror.h"
#include "server.h"

#define SCREEN_FILE 78                  // smaller than NO_FILE in process.h
#define KEEPALIVE   "15"                // seconds, without an answer it ends after 3

// ---- The session as a file ----

static ssize_t read_screen(void *data, size_t size)
{
    return mirror_read(data, size);
}

static ssize_t write_keys(const void *data, size_t size)
{
    size_t room = mirror_room();
    if (size > room) size = room;
    if (size == 0) {
        errno = EAGAIN;
        return -1;
    }
    mirror_type(data, size);
    return size;
}

static int ready(int write)
{
    return write ? mirror_room() > 0 : mirror_changed();
}

static const struct special_file session_file = {
    SCREEN_FILE, read_screen, write_keys, ready
};

// ---- Requests of the other side ----

static struct { int columns, rows, terminal; struct Channel *channel; } visitor;

static void read_size(void)
{
    int columns = buf_getint(ses.payload), rows = buf_getint(ses.payload);
    buf_getint(ses.payload);            // the same in pixels
    buf_getint(ses.payload);
    visitor.columns = columns > 0 && columns < 10000 ? columns : 0;
    visitor.rows    = rows    > 0 && rows    < 10000 ? rows    : 0;
}

static int show_session(struct Channel *channel)
{
    // A key can be limited in authorized_keys. We cannot start the only command that is
    // allowed for it, so nothing is
    if (!visitor.terminal || visitor.channel || svr_pubkey_has_forced_command())
        return DROPBEAR_FAILURE;
    visitor.channel = channel;
    mirror_size(visitor.columns, visitor.rows);
    channel->readfd = channel->writefd = SCREEN_FILE;
    channel->bidir_fd = 0;
    ses.maxfd = MAX(ses.maxfd, SCREEN_FILE);
    return DROPBEAR_SUCCESS;
}

static void request(struct Channel *channel)
{
    int result = DROPBEAR_FAILURE;
    char *type = buf_getstring(ses.payload, 0);
    int answer = buf_getbool(ses.payload);
    if (strcmp(type, "pty-req") == 0 && svr_pubkey_allows_pty()) {
        m_free_direct(buf_getstring(ses.payload, 0));   // name of the terminal
        read_size();
        visitor.terminal = 1;
        result = DROPBEAR_SUCCESS;
    } else if (strcmp(type, "window-change") == 0 && visitor.channel == channel) {
        read_size();
        mirror_size(visitor.columns, visitor.rows);
        result = DROPBEAR_SUCCESS;
    } else if (strcmp(type, "shell") == 0) {
        result = show_session(channel);
    }
    m_free(type);
    if (!answer) return;
    if (result == DROPBEAR_SUCCESS) send_msg_channel_success(channel);
    else                            send_msg_channel_failure(channel);
}

static int may_close(struct Channel *channel)
{
    // The session itself never ends
    return visitor.channel != channel || channel->recv_eof || channel->recv_close;
}

static void cleanup(const struct Channel *channel)
{
    if (visitor.channel == channel) visitor.channel = 0;
}

const struct ChanType svrchansess = {
    .name = "session", .check_close = may_close, .reqhandler = request, .cleanup = cleanup
};

// There are no processes
void svr_chansessinitialise(void) { }
void svr_chansess_checksignal(void) { }

// ---- Start ----

// What a program on the second core prints appears in dmesg
static void print_message(int priority, const char *format, va_list values)
{
    char text[400];
    (void)priority;
    vsnprintf(text, sizeof text, format, values);
    // The user name comes from somebody we do not know yet
    for (char *s = text; *s; s++)
        if (*s < ' ' || *s > '~') *s = '?';
    fprintf(stderr, "%s\n", text);
}

void server_run(int tcp, const char *key_file)
{
    char *args[] = { "sshd", "-r", (char *)key_file, "-K", KEEPALIVE, 0 };
    _dropbear_exit = svr_dropbear_exit;
    _dropbear_log  = print_message;
    special_file   = &session_file;
    svr_getopts(5, args);
    crypto_init();
    load_all_hostkeys();
    seedrandom();
    svr_session(socket_accepted(tcp), -1);
}
