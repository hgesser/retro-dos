// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// wpa.c: see wpa.h. From the standards IEEE 802.11 (the messages), RFC 8018 (PBKDF2),
// RFC 2104 (HMAC), FIPS 180-4 (SHA-1), FIPS 197 (AES) and RFC 3394 (wrapped keys)

#include "wpa.h"
#include "rng.h"

#define copy  __builtin_memcpy
#define clear(p, n) __builtin_memset(p, 0, n)

// ---- SHA-1 ----

#define HASH 20
struct sha1 {
    uint32_t h[5];
    uint32_t size;
    uint8_t  block[64];
};

static uint32_t rotate(uint32_t x, int n)
{
    return x << n | x >> (32 - n);
}

static void sha1_block(uint32_t h[5], const uint8_t *p)
{
    uint32_t w[80];
    for (int i = 0; i < 16; i++, p += 4)
        w[i] = (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
    for (int i = 16; i < 80; i++)
        w[i] = rotate(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; i++) {
        uint32_t t = rotate(a, 5) + e + w[i];
        if (i < 20)      t += ((b & c) | (~b & d)) + 0x5A827999;
        else if (i < 40) t += (b ^ c ^ d) + 0x6ED9EBA1;
        else if (i < 60) t += ((b & c) | (b & d) | (c & d)) + 0x8F1BBCDC;
        else             t += (b ^ c ^ d) + 0xCA62C1D6;
        e = d;
        d = c;
        c = rotate(b, 30);
        b = a;
        a = t;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
}

static void sha1_start(struct sha1 *s)
{
    static const uint32_t first[5] = {
        0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0
    };
    copy(s->h, first, sizeof first);
    s->size = 0;
}

static void sha1_add(struct sha1 *s, const uint8_t *data, uint32_t size)
{
    while (size-- > 0) {
        s->block[s->size++ % 64] = *data++;
        if (s->size % 64 == 0) sha1_block(s->h, s->block);
    }
}

static void sha1_end(struct sha1 *s, uint8_t out[HASH])
{
    uint32_t bits = s->size * 8;
    uint8_t c = 0x80;
    do {
        sha1_add(s, &c, 1);
        c = 0;
    } while (s->size % 64 != 56);
    uint8_t length[8] = { 0, 0, 0, 0, bits >> 24, bits >> 16, bits >> 8, bits };
    sha1_add(s, length, 8);
    for (int i = 0; i < HASH; i++) out[i] = s->h[i / 4] >> (24 - i % 4 * 8);
}

// ---- HMAC: a hash that only somebody with the key can calculate ----

struct hmac { struct sha1 inner, outer; };

static void hmac_start(struct hmac *m, const uint8_t *key, uint32_t size)
{
    uint8_t pad[64] = { 0 };
    copy(pad, key, size);                   // never more than 64 here
    for (int i = 0; i < 64; i++) pad[i] ^= 0x36;
    sha1_start(&m->inner);
    sha1_add(&m->inner, pad, 64);
    for (int i = 0; i < 64; i++) pad[i] ^= 0x36 ^ 0x5C;
    sha1_start(&m->outer);
    sha1_add(&m->outer, pad, 64);
    clear(pad, sizeof pad);
}

static void hmac_end(struct hmac *m, uint8_t out[HASH])
{
    sha1_end(&m->inner, out);
    sha1_add(&m->outer, out, HASH);
    sha1_end(&m->outer, out);
}

// ---- The master key ----

// Slow on purpose, so that nobody can try many passwords
static void stretch(uint8_t master[32], const char *password, uint32_t length,
                    const uint8_t *name, uint32_t name_length)
{
    struct hmac key, m;
    hmac_start(&key, (const uint8_t *)password, length);
    for (uint32_t part = 1; part <= 2; part++) {
        uint8_t u[HASH], sum[HASH], number[4] = { 0, 0, 0, part };
        m = key;
        sha1_add(&m.inner, name, name_length);
        sha1_add(&m.inner, number, 4);
        hmac_end(&m, u);
        copy(sum, u, HASH);
        for (int i = 1; i < 4096; i++) {
            m = key;
            sha1_add(&m.inner, u, HASH);
            hmac_end(&m, u);
            for (int k = 0; k < HASH; k++) sum[k] ^= u[k];
        }
        copy(master + (part - 1) * HASH, sum, part == 1 ? HASH : 32 - HASH);
    }
    clear(&key, sizeof key);
    clear(&m, sizeof m);
}

static uint8_t digit(char c)
{
    return c <= '9' ? c - '0' : (c & 0xDF) - 'A' + 10;
}

void wpa_start(struct wpa *w, const uint8_t our_address[6], const char *password,
               const uint8_t *name, uint32_t name_length)
{
    uint32_t length = 0;
    clear(w, sizeof *w);
    copy(w->our_address, our_address, 6);
    while (password[length]) length++;
    if (length == 64)                       // wlanconf.c has checked the digits
        for (int i = 0; i < 32; i++)
            w->master[i] = digit(password[2 * i]) << 4 | digit(password[2 * i + 1]);
    else
        stretch(w->master, password, length, name, name_length);
}

// ---- AES, only decrypting with 128 bits ----

static uint8_t times2(uint8_t x)
{
    return x << 1 ^ (x & 0x80 ? 0x1B : 0);
}

static uint8_t times(uint8_t x, uint8_t y)
{
    uint8_t r = 0;
    for (; y; y >>= 1, x = times2(x))
        if (y & 1) r ^= x;
    return r;
}

static uint8_t box[256], back[256];

// The table in the standard comes from this calculation
static void make_boxes(void)
{
    uint8_t p = 1, q = 1;                   // q = 1 / p
    if (box[0]) return;
    do {
        p ^= times2(p);                     // * 3
        q ^= q << 1;                        // / 3
        q ^= q << 2;
        q ^= q << 4;
        if (q & 0x80) q ^= 0x09;
        uint8_t x = q ^ (q << 1 | q >> 7) ^ (q << 2 | q >> 6) ^ (q << 3 | q >> 5)
                      ^ (q << 4 | q >> 4) ^ 0x63;
        box[p]  = x;
        back[x] = p;
    } while (p != 1);
    back[0x63] = 0;
    box[0]     = 0x63;
}

static void aes_keys(uint8_t keys[176], const uint8_t key[16])
{
    uint8_t round = 1;
    make_boxes();
    copy(keys, key, 16);
    for (int i = 16; i < 176; i += 4) {
        uint8_t t[4];
        copy(t, keys + i - 4, 4);
        if (i % 16 == 0) {
            uint8_t first = t[0];
            t[0]  = box[t[1]] ^ round;
            t[1]  = box[t[2]];
            t[2]  = box[t[3]];
            t[3]  = box[first];
            round = times2(round);
        }
        for (int k = 0; k < 4; k++) keys[i + k] = keys[i + k - 16] ^ t[k];
    }
}

static void aes_decrypt(const uint8_t keys[176], uint8_t b[16])
{
    for (int i = 0; i < 16; i++) b[i] ^= keys[160 + i];
    for (int round = 9; round >= 0; round--) {
        uint8_t t[16];
        for (int i = 0; i < 16; i++) t[(i + i % 4 * 4) % 16] = back[b[i]];
        for (int i = 0; i < 16; i++) t[i] ^= keys[round * 16 + i];
        for (int i = 0; i < 16; i++) {
            const uint8_t *c = t + i / 4 * 4;
            b[i] = round == 0 ? t[i]
                 : times(c[i % 4], 14) ^ times(c[(i + 1) % 4], 11)
                 ^ times(c[(i + 2) % 4], 13) ^ times(c[(i + 3) % 4], 9);
        }
    }
}

// size bytes, the result is 8 shorter. 0 = OK, otherwise it is not from somebody who has
// the key
static int unwrap(const uint8_t key[16], uint8_t *data, uint32_t size)
{
    uint8_t keys[176], b[16], a[8];
    if (size < 24 || size % 8) return -1;
    uint32_t n = size / 8 - 1;
    aes_keys(keys, key);
    copy(a, data, 8);
    __builtin_memmove(data, data + 8, size - 8);
    for (uint32_t t = 6 * n; t > 0; t--) {
        uint8_t *r = data + (t - 1) % n * 8;
        copy(b, a, 8);
        copy(b + 8, r, 8);
        for (int i = 0; i < 4; i++) b[7 - i] ^= t >> 8 * i;
        aes_decrypt(keys, b);
        copy(a, b, 8);
        copy(r, b + 8, 8);
    }
    clear(keys, sizeof keys);
    clear(b, sizeof b);
    uint8_t wrong = 0;
    for (int i = 0; i < 8; i++) wrong |= a[i] ^ 0xA6;
    return wrong ? -1 : 0;
}

// ---- The messages ----

// Two addresses and the type, then these. All numbers are big-endian
#define ETHERNET     14
#define VERSION      (ETHERNET + 0)
#define KIND         (ETHERNET + 1)         // 3 = about keys
#define LENGTH       (ETHERNET + 2)         // of what follows
#define KEY_KIND     (ETHERNET + 4)         // 2 = WPA2
#define FLAGS        (ETHERNET + 5)
#define   AES_SHA1     0x0002               // bits 0 to 2: which methods
#define   PAIR         0x0008               // about the key for two, not for everybody
#define   INSTALL      0x0040
#define   WANTS_ANSWER 0x0080
#define   SIGNED       0x0100
#define   SECURE       0x0200
#define   FAILED       0x0400
#define   REQUEST      0x0800
#define   ENCRYPTED    0x1000
#define COUNTER      (ETHERNET + 9)
#define NUMBER       (ETHERNET + 17)
#define SIGNATURE    (ETHERNET + 81)
#define DATA_LENGTH  (ETHERNET + 97)
#define DATA         (ETHERNET + 99)

// WPA2 with a password and AES for both kinds of packets, as an element of a beacon
const uint8_t wpa_offer[WPA_OFFER] = {
    48, WPA_OFFER - 2, 1, 0,
    0x00, 0x0F, 0xAC, 4,                    // to everybody: AES
    1, 0, 0x00, 0x0F, 0xAC, 4,              // for two: AES
    1, 0, 0x00, 0x0F, 0xAC, 2,              // with a password
    0, 0
};

static uint32_t big(const uint8_t *p)
{
    return p[0] << 8 | p[1];
}

static int compare(const uint8_t *a, const uint8_t *b, uint32_t size)
{
    for (; size > 0; size--, a++, b++)
        if (*a != *b) return *a < *b ? -1 : 1;
    return 0;
}

// From everything that both sides know by now
static void make_keys(struct wpa *w)
{
    static const char text[] = "Pairwise key expansion";    // with the 0 at the end
    int we = compare(w->our_address, w->address, 6) < 0;
    int ours = compare(w->our_number, w->their_number, 32) < 0;
    struct hmac key, m;
    uint8_t hash[HASH];
    hmac_start(&key, w->master, 32);
    for (uint8_t i = 0; i < 3; i++) {
        m = key;
        sha1_add(&m.inner, (const uint8_t *)text, sizeof text);
        sha1_add(&m.inner, we ? w->our_address : w->address, 6);
        sha1_add(&m.inner, we ? w->address : w->our_address, 6);
        sha1_add(&m.inner, ours ? w->our_number : w->their_number, 32);
        sha1_add(&m.inner, ours ? w->their_number : w->our_number, 32);
        sha1_add(&m.inner, &i, 1);
        hmac_end(&m, hash);
        copy(w->next_keys + i * HASH, hash, i < 2 ? HASH : 48 - 2 * HASH);
    }
    clear(&key, sizeof key);
    clear(&m, sizeof m);
    clear(hash, sizeof hash);
}

// Over the message without the two addresses, with zeros where it belongs
static void sign(const uint8_t *keys, const uint8_t *packet, uint32_t end, uint8_t out[16])
{
    static const uint8_t zeros[16];
    struct hmac m;
    uint8_t hash[HASH];
    hmac_start(&m, keys, 16);
    sha1_add(&m.inner, packet + ETHERNET, SIGNATURE - ETHERNET);
    sha1_add(&m.inner, zeros, 16);
    sha1_add(&m.inner, packet + SIGNATURE + 16, end - SIGNATURE - 16);
    hmac_end(&m, hash);
    copy(out, hash, 16);
    clear(&m, sizeof m);
}

static uint32_t make_answer(const struct wpa *w, const uint8_t *keys, const uint8_t *packet,
                            uint32_t flags, const uint8_t *data, uint32_t size,
                            uint8_t *answer)
{
    uint32_t length = DATA - KEY_KIND + size;
    uint8_t signature[16];
    clear(answer, DATA + size);
    copy(answer,     w->address, 6);
    copy(answer + 6, w->our_address, 6);
    answer[12]         = WPA_PACKET >> 8;
    answer[13]         = WPA_PACKET & 0xFF;
    answer[VERSION]    = packet[VERSION] < 2 ? 1 : 2;
    answer[KIND]       = 3;
    answer[LENGTH + 1] = length;
    answer[KEY_KIND]   = 2;
    flags |= AES_SHA1 | SIGNED;
    answer[FLAGS]      = flags >> 8;
    answer[FLAGS + 1]  = flags;
    copy(answer + COUNTER, packet + COUNTER, 8);
    if (size) {                             // only the first answer has these
        copy(answer + NUMBER, w->our_number, 32);
        answer[DATA_LENGTH + 1] = size;
        copy(answer + DATA, data, size);
    }
    sign(keys, answer, DATA + size, signature);
    copy(answer + SIGNATURE, signature, 16);
    return DATA + size;
}

// Find the key for packets to everybody in the decrypted data. 0 = OK
static int find_group_key(const uint8_t *p, uint32_t size, uint8_t key[WPA_KEY],
                          uint32_t *index)
{
    while (size >= 2 && size - 2 >= p[1]) {
        uint32_t n = p[1];
        if (p[0] == 0xDD && n == 0) break;          // the rest only fills it up
        if (p[0] == 0xDD && n == 6 + WPA_KEY && compare(p + 2, wpa_offer + 4, 3) == 0
            && p[5] == 1) {
            *index = p[6] & 3;
            copy(key, p + 8, WPA_KEY);
            return 0;
        }
        p    += 2 + n;
        size -= 2 + n;
    }
    return -1;
}

int wpa_receive(struct wpa *w, const uint8_t *packet, uint32_t size,
                uint8_t *answer, uint32_t *answer_size)
{
    if (size < DATA || big(packet + 12) != WPA_PACKET || packet[KIND] != 3 ||
        packet[KEY_KIND] != 2) return 0;
    uint32_t end = KEY_KIND + big(packet + LENGTH), flags = big(packet + FLAGS),
             length = big(packet + DATA_LENGTH);
    if (end > size || end < DATA || length > end - DATA || (flags & 7) != AES_SHA1 ||
        !(flags & WANTS_ANSWER) || flags & (FAILED | REQUEST)) return 0;
    // An old message again? Only one with a signature can tell what the last number was
    if (w->have_counter && compare(packet + COUNTER, w->counter, 8) <= 0) return 0;

    if (flags & PAIR && !(flags & SIGNED)) {
        // First message: a random number. Anybody can send it, so the keys that we have
        // stay until there is a signed one
        if (!w->have_next || compare(w->address, packet + 6, 6) != 0 ||
            compare(w->their_number, packet + NUMBER, 32) != 0) {
            if (rng_read(w->our_number, 32) != 0) return 0;
            copy(w->address, packet + 6, 6);
            copy(w->their_number, packet + NUMBER, 32);
            make_keys(w);
            w->have_next = 1;
        }
        *answer_size = make_answer(w, w->next_keys, packet, PAIR, wpa_offer, WPA_OFFER,
                                   answer);
        return WPA_ANSWER;
    }

    // All others are signed and carry a key
    const uint8_t *keys = flags & PAIR && w->have_next ? w->next_keys : w->keys;
    if (!(flags & SIGNED) || !(flags & ENCRYPTED) || !(flags & SECURE) ||
        (keys == w->keys && !w->have_keys) || compare(w->address, packet + 6, 6) != 0)
        return 0;
    if (flags & PAIR && (!(flags & INSTALL) ||
                         compare(w->their_number, packet + NUMBER, 32) != 0)) return 0;
    uint8_t signature[16], wrong = 0;
    sign(keys, packet, end, signature);
    for (int i = 0; i < 16; i++) wrong |= signature[i] ^ packet[SIGNATURE + i];
    if (wrong) return 0;

    static uint8_t data[512];
    uint8_t group[WPA_KEY];
    uint32_t index;
    if (length > sizeof data) return 0;
    copy(data, packet + DATA, length);
    int r = unwrap(keys + 16, data, length);
    if (r == 0) r = find_group_key(data, length - 8, group, &index);
    clear(data, sizeof data);
    if (r != 0) return 0;

    // It is from the access point. If our answer gets lost it sends the same key again.
    // Using that from the beginning once more would help somebody who listens, so the
    // chip only gets what it does not have
    int todo = WPA_ANSWER;
    copy(w->counter, packet + COUNTER, 8);
    w->have_counter = 1;
    *answer_size = make_answer(w, keys, packet, flags & PAIR ? PAIR | SECURE : SECURE, 0, 0,
                               answer);
    if (keys == w->next_keys) {
        copy(w->keys, w->next_keys, sizeof w->keys);
        clear(w->next_keys, sizeof w->next_keys);
        w->have_next = 0;
        w->have_keys = 1;
        todo |= WPA_PAIR_KEY;
    }
    if (!w->have_group || w->group_index != index ||
        compare(w->group_key, group, WPA_KEY) != 0) {
        copy(w->group_key, group, WPA_KEY);
        w->group_index = index;
        w->have_group  = 1;
        todo |= WPA_GROUP;
    }
    clear(group, sizeof group);
    return todo;
}
