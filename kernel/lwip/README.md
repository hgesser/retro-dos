# lwIP

TCP/IP for the kernel. `src` and `COPYING` come unchanged from **lwIP 2.2.1**
(tag `STABLE-2_2_1_RELEASE` of https://github.com/lwip-tcpip/lwip, the mirror of
https://savannah.nongnu.org/projects/lwip/), fetched on December 30, 2026. The
license is 3-clause BSD, see `COPYING`. Files that are not needed are missing:
IPv6, TCP (follows later), PPP, the interfaces for threads and the applications.

`port` and this file belong to Retro-DOS and are under its license (GPL, version 2
or later):

- `lwipopts.h` selects the parts we use
- `arch/cc.h`, `string.h`, `stdlib.h` and `port.c` connect lwIP to the kernel

The rest of the kernel only uses lwIP through `kernel/net.h`.
