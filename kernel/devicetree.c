// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// devicetree.c: see devicetree.h. The format is described at devicetree.org, chapter
// "Flattened Devicetree"

#include "devicetree.h"
#include "bios.h"

uint64_t device_tree;               // where it is, from start.S

#define MAGIC      0xD00DFEED
#define NODE_START 1                // followed by its name
#define NODE_END   2
#define PROPERTY   3                // followed by size, place of its name, value
#define NOTHING    4

static uint32_t get(const uint8_t *p)   // all numbers are big-endian
{
    return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

// Compare a text in the tree that must end before limit
static int equal(const uint8_t *tree, uint32_t at, uint32_t limit, const char *text)
{
    for (; at < limit; at++, text++) {
        if (tree[at] != (uint8_t)*text) return 0;
        if (!*text) return 1;
    }
    return 0;
}

int device_tree_wlan(uint8_t mac[6])
{
    uint32_t magic;
    if (!device_tree || device_tree % 8 || device_tree >= 0x3FE00000 ||
        !probe_read(device_tree, &magic) || __builtin_bswap32(magic) != MAGIC) return -1;
    const uint8_t *tree = (const uint8_t *)device_tree;
    uint32_t size = get(tree + 4), at = get(tree + 8), strings = get(tree + 12);
    if (size < 40 || size > 0x200000 || at % 4 || at >= size || strings >= size)
        return -1;

    int inside = 0;                     // in the node of the chip
    while (at + 4 <= size) {
        uint32_t what = get(tree + at);
        at += 4;
        if (what == NODE_START) {
            inside = equal(tree, at, size, "wifi@1") || equal(tree, at, size, "wifi");
            while (at < size && tree[at]) at++;
            at = (at + 4) & ~3u;
        } else if (what == PROPERTY) {
            if (at + 8 > size) return -1;
            uint32_t length = get(tree + at), name = get(tree + at + 4);
            at += 8;
            if (length > size - at || name >= size - strings) return -1;
            if (inside && length == 6 &&
                equal(tree, strings + name, size, "local-mac-address")) {
                uint8_t any = 0;
                for (int i = 0; i < 6; i++) any |= mac[i] = tree[at + i];
                return any && !(mac[0] & 1) ? 0 : -1;
            }
            at = (at + length + 3) & ~3u;
        } else if (what == NODE_END) {
            inside = 0;
        } else if (what != NOTHING) {
            return -1;                  // the end, or not what we expect
        }
    }
    return -1;
}
