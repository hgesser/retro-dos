// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// server.c: what somebody can do who has logged in. svr-chansession.c of Dropbear would
// start a program for each of them. Here everybody gets the session that is running, and
// can copy files at the same time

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
#include "ssh.h"
#include "mirror.h"
#include "server.h"
#include "transfer.h"

#define SCREEN_FILE (FIRST_TRANSFER - 1)
#define WINDOW      "131072"            // so much may be on the way to us
#define NOT_OPEN    -2                  // as in common-channel.c
#define KEEPALIVE   "15"                // seconds, without an answer it ends after 3

// ---- The session as a file ----

static ssize_t read_file(int fd, void *data, size_t size)
{
    return fd == SCREEN_FILE ? (ssize_t)mirror_read(data, size) : transfer_read(fd, data, size);
}

static ssize_t write_file(int fd, const void *data, size_t size)
{
    if (fd != SCREEN_FILE) return transfer_write(fd, data, size);
    size_t room = mirror_room();
    if (size > room) size = room;
    if (size == 0) {
        errno = EAGAIN;
        return -1;
    }
    mirror_type(data, size);
    return size;
}

static int file_ready(int fd, int write)
{
    if (fd != SCREEN_FILE) return transfer_ready(fd, write);
    return write ? mirror_room() > 0 : mirror_changed();
}

static int close_file(int fd)
{
    return fd == SCREEN_FILE ? 0 : transfer_close(fd);
}

static const struct special_file files = {
    SCREEN_FILE, 1 + 2 * TRANSFERS, read_file, write_file, file_ready, close_file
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
    if (!visitor.terminal || visitor.channel || channel->readfd != NOT_OPEN || svr_pubkey_has_forced_command())
        return DROPBEAR_FAILURE;
    visitor.channel = channel;
    mirror_size(visitor.columns, visitor.rows);
    channel->readfd = channel->writefd = SCREEN_FILE;
    channel->bidir_fd = 0;
    ses.maxfd = MAX(ses.maxfd, SCREEN_FILE);
    return DROPBEAR_SUCCESS;
}

// The command "scp ...", or the name of a subsystem. There is only "sftp"
static int copy_files(struct Channel *channel, int is_command)
{
    int result = DROPBEAR_FAILURE;
    char *text = buf_getstring(ses.payload, 0);
    if (channel->readfd == NOT_OPEN && !svr_pubkey_has_forced_command()
        && (is_command || strcmp(text, "sftp") == 0)) {
        int fd = transfer_start(is_command ? text : 0);
        if (fd >= 0) {
            channel->writefd = fd;
            channel->readfd = fd + 1;
            channel->bidir_fd = 0;
            channel->typedata = (void *)(intptr_t)fd;   // until its status is sent
            ses.maxfd = MAX(ses.maxfd, fd + 1);
            result = DROPBEAR_SUCCESS;
        }
    }
    m_free(text);
    return result;
}

static void send_status(struct Channel *channel, int status)
{
    CHECKCLEARTOWRITE();
    buf_putbyte(ses.writepayload, SSH_MSG_CHANNEL_REQUEST);
    buf_putint(ses.writepayload, channel->remotechan);
    buf_putstring(ses.writepayload, "exit-status", 11);
    buf_putbyte(ses.writepayload, 0);   // it does not need an answer
    buf_putint(ses.writepayload, status);
    encrypt_packet();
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
    } else if (strcmp(type, "exec") == 0 || strcmp(type, "subsystem") == 0) {
        result = copy_files(channel, *type == 'e');
    }
    m_free(type);
    if (!answer) return;
    if (result == DROPBEAR_SUCCESS) send_msg_channel_success(channel);
    else                            send_msg_channel_failure(channel);
}

static int may_close(struct Channel *channel)
{
    if (channel->recv_close || channel->sent_close) return 1;
    // The session itself never ends
    if (visitor.channel == channel) return channel->recv_eof;
    if (!channel->typedata) return 1;
    int status = transfer_status((int)(intptr_t)channel->typedata);
    if (status < 0) return 0;
    send_status(channel, status);
    channel->typedata = 0;
    return 1;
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
    char *args[] = { "sshd", "-r", (char *)key_file, "-K", KEEPALIVE, "-W", WINDOW, 0 };
    _dropbear_exit = svr_dropbear_exit;
    _dropbear_log  = print_message;
    special_file   = &files;
    svr_getopts(7, args);
    crypto_init();
    load_all_hostkeys();
    seedrandom();
    svr_session(socket_accepted(tcp), -1);
}
