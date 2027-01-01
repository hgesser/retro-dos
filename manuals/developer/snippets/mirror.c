// Retro-DOS, developer manual
// SPDX-License-Identifier: GPL-2.0-or-later
// mirror.c: waits at TCP port 7777 and sends everything back

#include <stdio.h>
#include <bdos.h>

int main(void)
{
    static char buf[4096];
    int waiting = bdos_call(0x117, 7777);
    if (waiting < 0) {
        printf("Cannot wait at port 7777, error %d\n", waiting);
        return 1;
    }
    puts("Waiting, Ctrl-C ends the program");
    for (;;) {
        struct tcp_accept from = { .socket = waiting, .timeout = 1000 };
        int socket = bdos_call(0x118, (uint64_t)&from);
        if (socket < 0) continue;               // nobody during this second

        struct tcp_data data = { .socket = socket, .timeout = 60000, .data = buf };
        for (;;) {
            data.size = sizeof buf;
            if (bdos_call(0x114, (uint64_t)&data) != 0 || data.size == 0) break;
            if (bdos_call(0x113, (uint64_t)&data) != 0) break;
        }
        bdos_call(0x115, socket);
    }
}
