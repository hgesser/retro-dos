// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// wlanconf.c: read wpa_supplicant.conf, see wlanconf.h
//
//   country=DE
//   network={
//       ssid="name"
//       psk="password"
//   }

#include "wlanconf.h"
#include "bios.h"
#include "log.h"

static void complain(uint32_t line, const char *what)
{
    log_start(LOG_NOTICE, "wlan");
    print("wpa_supplicant.conf, line ");  print_decimal(line);
    print(": ");                          print(what);
    log_end();
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c |= 0x20;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

static int is(const char *s, uint32_t size, const char *word)
{
    uint32_t n = 0;
    while (word[n]) n++;
    return n == size && __builtin_memcmp(s, word, n) == 0;
}

static int contains(const char *s, uint32_t size, const char *word)
{
    uint32_t n = 0;
    while (word[n]) n++;
    for (uint32_t i = 0; i + n <= size; i++)
        if (__builtin_memcmp(s + i, word, n) == 0) return 1;
    return 0;
}

static int32_t number(const char *s, uint32_t size)
{
    int32_t v = 0;
    int minus = size > 0 && *s == '-';
    for (uint32_t i = minus; i < size && i < 9 && s[i] >= '0' && s[i] <= '9'; i++)
        v = v * 10 + s[i] - '0';
    return minus ? -v : v;
}

// "text", or without quotes hexadecimal digits for each byte. Returns the length,
// -1 = neither of them, or too long
static int read_name(const char *s, uint32_t size, uint8_t *name)
{
    if (size >= 2 && s[0] == '"' && s[size - 1] == '"') {
        if (size - 2 > 32) return -1;
        __builtin_memcpy(name, s + 1, size - 2);
        return size - 2;
    }
    if (size % 2 || size > 64) return -1;
    for (uint32_t i = 0; i < size; i += 2) {
        int a = hex_digit(s[i]), b = hex_digit(s[i + 1]);
        if (a < 0 || b < 0) return -1;
        name[i / 2] = a << 4 | b;
    }
    return size / 2;
}

static int read_password(const char *s, uint32_t size, char *password)
{
    if (size >= 2 && s[0] == '"' && s[size - 1] == '"') {
        s++;
        size -= 2;
        if (size < 8 || size > 63) return -1;
    } else {
        if (size != 64) return -1;
        for (uint32_t i = 0; i < size; i++)
            if (hex_digit(s[i]) < 0) return -1;
    }
    __builtin_memcpy(password, s, size);
    password[size] = 0;
    return 0;
}

static void add(struct wlan_config *config, const struct wlan_login *login)
{
    uint32_t i = config->count++;
    for (; i > 0 && config->networks[i - 1].priority < login->priority; i--)
        config->networks[i] = config->networks[i - 1];
    config->networks[i] = *login;
}

void wlan_read_config(struct wlan_config *config, const char *text, uint32_t size)
{
    __builtin_memset(config, 0, sizeof *config);
    struct wlan_login login;
    int inside = 0, open = 0, usable = 0;
    uint32_t start = 0;                         // line where the network begins
    uint32_t line = 0;
    uint32_t at = 0;

    // Some editors for Windows begin a text in UTF-8 with this mark
    if (size >= 3 && __builtin_memcmp(text, "\xEF\xBB\xBF", 3) == 0) at = 3;
    while (at < size) {
        const char *s = text + at;
        uint32_t n = 0;
        while (at + n < size && s[n] != '\n') n++;
        at += n + 1;
        line++;
        while (n > 0 && (*s == ' ' || *s == '\t')) s++, n--;
        if (n == 0 || *s == '#') continue;
        // A comment can follow. As on Linux, text in quotes goes up to the last quote
        // of the line, so a password can contain # and quotes
        uint32_t end = 0;
        while (end < n && s[end] != '"' && s[end] != '#') end++;
        if (end < n && s[end] == '"') {
            for (end = n; s[end - 1] != '"'; end--)
                ;
            while (end < n && s[end] != '#') end++;
        }
        n = end;
        while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r')) n--;
        if (n == 0) continue;

        if (is(s, n, "}")) {
            if (!inside) {
                complain(line, "} without network={");
                continue;
            }
            inside = 0;
            if (!usable) continue;
            if (login.name_length == 0)
                complain(start, "this network has no ssid");
            else if (!login.password[0] && !open)
                complain(start, "this network has no psk. An open one needs key_mgmt=NONE");
            else if (config->count == WLAN_NETWORKS)
                complain(start, "too many networks");
            else {
                if (open) login.password[0] = 0;
                add(config, &login);
            }
            continue;
        }

        uint32_t key = 0;
        while (key < n && s[key] != '=') key++;
        if (key == n) {
            complain(line, "not understood");
            continue;
        }
        const char *value = s + key + 1;
        uint32_t length = n - key - 1;
        if (is(s, key, "network")) {
            if (inside) complain(line, "the network before has no }");
            __builtin_memset(&login, 0, sizeof login);
            inside = usable = 1;
            open   = 0;
            start  = line;
            if (!is(value, length, "{")) complain(line, "{ expected");
        } else if (!inside) {
            // Linux knows many more settings, they have no meaning here
            if (!is(s, key, "country")) continue;
            if (length == 2 && value[0] >= 'A' && value[0] <= 'Z' &&
                value[1] >= 'A' && value[1] <= 'Z')
                __builtin_memcpy(config->country, value, 2);
            else
                complain(line, "a country has two capital letters");
        } else if (is(s, key, "ssid")) {
            int r = read_name(value, length, login.name);
            if (r > 0) {
                login.name_length = r;
            } else {
                complain(line, "the ssid needs 1 to 32 characters in quotes");
                usable = 0;
            }
        } else if (is(s, key, "psk")) {
            if (read_password(value, length, login.password) != 0) {
                complain(line, "the psk needs 8 to 63 characters in quotes, or 64 "
                               "hexadecimal digits without them");
                usable = 0;
            }
        } else if (is(s, key, "key_mgmt")) {
            open = contains(value, length, "NONE");
            if (!open && !contains(value, length, "WPA-PSK")) {
                complain(line, "only WPA-PSK and NONE are possible");
                usable = 0;
            }
        } else if (is(s, key, "priority")) {
            login.priority = number(value, length);
        } else if (is(s, key, "disabled")) {
            if (number(value, length) == 1) usable = 0;
        }
    }
    if (inside) complain(start, "this network has no }");
    __builtin_memset(&login, 0, sizeof login);
}
