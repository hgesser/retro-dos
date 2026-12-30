// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// http.h: ask a web server for a file

#pragma once
#include <stdint.h>

#define URL_SIZE 2048

struct url {
    char     host[256];
    unsigned port;
    int      secure;                    // https
    char     path[URL_SIZE];            // with the part behind "?"
};

// Take an address apart, "http://" can be missing. 0 = it has reported an error
int url_parse(struct url *url, const char *text);

// Ask for the file and follow when the server sends us elsewhere. Changes url.
// 0 = OK, now fetch the content with http_read
int http_open(struct url *url);
int64_t http_size(void);                // -1 = the server does not tell
// Number of bytes, 0 = end, negative = it has reported an error
int http_read(void *data, unsigned room);
void http_close(void);
