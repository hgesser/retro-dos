# sniffer

Shows the packets that go over the network adapter, and writes them to files that
Wireshark and `tcpdump` can read.

## Examples

Show what comes in, until you press `q`, Esc or Ctrl-C:

```
sniffer
```

Only one program runs at a time. To see what another one does, let `sniffer` start it. The
packets appear when it has finished:

```
sniffer -run ping -n 2 192.168.1.1
sniffer dns -run host example.org
sniffer -w d:\web.pcap tcp -run wget http://example.org/
```

Each line shows the time, the protocol, the sender with its port, the receiver and the
number of bytes, if there are any. For TCP it also has the flags, for example `SYN` for
the start of a connection and `FIN` for the end:

```
23:00:00.928 TCP  10.0.2.15:52023 > 10.0.2.2:80 SYN
23:00:00.932 TCP  10.0.2.15:52023 > 10.0.2.2:80 PSH ACK 129 GET /x HTTP/1.1
```

| Option | Meaning |
|---|---|
| `-x` | show the contents, too, as numbers and characters |
| `-w file` | write the packets to a file (`pcap`) |
| `-r file` | show the packets of such a file, also one from another computer |
| `-n count` | stop after so many packets |
| `-s size` | keep only so many bytes of each packet, for example 100 for large downloads |
| `-q` | do not show packets, only write them |
| `-run command` | capture while this command runs. This must be the last option |

| Filter | Packets |
|---|---|
| `arp`, `ip`, `ip6`, `icmp`, `tcp`, `udp`, `dns`, `dhcp` | with this protocol |
| `port 80` | from or to this port |
| `host 192.168.1.1`, `host example.org` | from or to this device |

If there are several, all of them must be true. `not` reverses the next one, for example
`tcp not port 80`.

## Good to know

- We only see packets that we send, those for us and those for everybody. A switch does
  not pass on what other devices tell each other, and the adapter ignores multicast
- Packets are kept in 4 MB of memory. If this is full, new ones are lost, and `sniffer`
  tells how many. Then use `-s`
- The kernel looks for packets while it waits and with most calls of the BDOS, so the time
  is that of this moment, not of the arrival
- The files contain everything that was not encrypted, also passwords
