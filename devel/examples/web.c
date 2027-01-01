// web.c: fetches a page from a web server over TCP, only http and not https
// tcc web.c        web example.com /index.html

#include <stdio.h>
#include <string.h>
#include <bdos.h>
#include <netname.h>

static int fail(const char *what, int error)
{
    fprintf(stderr, "%s: %s\n", what, net_message(error));
    return 1;
}

int main(int argc, char **argv)
{
    static char buf[8192];
    uint8_t ip[1][4];

    if (argc < 2) {
        puts("Usage: web server [path]");
        return 1;
    }

    // 1. The address that belongs to the name
    int found = net_lookup(argv[1], ip, 1, 0);
    if (found < 1) return fail(argv[1], found ? found : ERR_NOT_FOUND);

    // 2. The connection
    struct tcp_connect to = { .port = 80, .timeout = 10000 };
    memcpy(to.ip, ip[0], 4);
    int socket = bdos_call(0x112, (uint64_t)&to);
    if (socket < 0) return fail("Connect", socket);

    // 3. The question
    snprintf(buf, sizeof buf, "GET %s HTTP/1.0\r\nHost: %s\r\n\r\n",
             argc > 2 ? argv[2] : "/", argv[1]);
    struct tcp_data data = { .socket = socket, .size = strlen(buf), .timeout = 10000,
                             .data = buf };
    int error = bdos_call(0x113, (uint64_t)&data);

    // 4. The answer, in pieces, until the server has finished
    while (error == 0) {
        data.size = sizeof buf;
        error = bdos_call(0x114, (uint64_t)&data);
        if (error || data.size == 0) break;
        fwrite(buf, 1, data.size, stdout);
    }
    bdos_call(0x115, socket);
    return error ? fail("Transfer", error) : 0;
}
