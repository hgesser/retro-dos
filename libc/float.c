// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// float.c: convert floating-point numbers to text and back, always rounded
// exactly

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

// ---- Number -> digits ----

#define BILLION   1000000000
#define MAX_WORDS 90                    // 9 digits each, the longest has 767

// number * factor, factor less than a billion
static int multiply(uint32_t *number, int words, uint32_t factor)
{
    uint64_t carry = 0;
    for (int i = 0; i < words; i++) {
        carry += (uint64_t)number[i] * factor;
        number[i] = carry % BILLION;
        carry /= BILLION;
    }
    if (carry) number[words++] = carry;
    return words;
}

// All digits of x > 0 to digits (room for FLOAT_DIGITS characters). Returns
// their number. The value is 0.DIGITS * 10 to the power of *exponent. Every
// floating-point number has a finite number of decimal places: m / 2^k becomes
// m * 5^k / 10^k, and m * 5^k is an integer
int __float_digits(double x, char *digits, int *exponent)
{
    int e;
    uint64_t m = (uint64_t)(frexp(x, &e) * 0x1p53);
    e -= 53;
    while ((m & 1) == 0) {
        m >>= 1;
        e++;
    }

    uint32_t number[MAX_WORDS];
    int words = 0;
    for (; m > 0; m /= BILLION) number[words++] = m % BILLION;
    int n = e;
    for (; n >= 29; n -= 29) words = multiply(number, words, 1u << 29);
    if (n > 0) words = multiply(number, words, 1u << n);
    for (; n <= -12; n += 12) words = multiply(number, words, 244140625);
    for (; n < 0; n++) words = multiply(number, words, 5);

    int len = 0;
    for (int i = words - 1; i >= 0; i--) {
        char part[9];
        for (int j = 8; j >= 0; j--) {
            part[j] = '0' + number[i] % 10;
            number[i] /= 10;
        }
        int skip = 0;                   // drop leading zeros only at the very
                                        // front
        if (len == 0) while (part[skip] == '0') skip++;
        memcpy(digits + len, part + skip, 9 - skip);
        len += 9 - skip;
    }
    *exponent = len + (e < 0 ? e : 0);
    while (len > 1 && digits[len - 1] == '0') len--;
    return len;
}

// Round to count digits, exactly in the middle to the even digit. count <= 0 is
// allowed: then 1 or nothing is left
int __round_digits(char *digits, int len, int count, int *exponent)
{
    if (count >= len) return len;
    if (count < 0) return 0;
    int up = digits[count] > '5'
             || (digits[count] == '5'
                 && (len > count + 1
                     || (count > 0 && (digits[count - 1] & 1))));
    len = count;
    if (up) {
        while (len > 0 && digits[len - 1] == '9') len--;
        if (len > 0) {
            digits[len - 1]++;
        } else {                        // 9.99 becomes 10.0
            digits[0] = '1';
            len = 1;
            ++*exponent;
        }
    }
    while (len > 0 && digits[len - 1] == '0') len--;
    return len;
}

// ---- Text -> number ----

// Decimal number 0.DIGITS * 10 to the power of point. Digits as numbers 0 to 9
#define MAX_DIGITS 800                  // more only change the result
struct decimal {                        // if it is exactly in the middle
    int     len, point, more;           // more: there was something after it
    uint8_t digit[MAX_DIGITS];
};

static void trim(struct decimal *d)
{
    while (d->len > 0 && d->digit[d->len - 1] == 0) d->len--;
    if (d->len == 0) d->point = 0;
}

// Divide by 2 to the power of k, k <= 59
static void shift_right(struct decimal *d, int k)
{
    uint64_t rest = 0;
    int in = 0, out = 0;
    while (rest >> k == 0) {            // up to the first digit of the result
        if (in >= d->len && rest == 0) {
            d->len = 0;
            return;
        }
        rest = rest * 10 + (in < d->len ? d->digit[in] : 0);
        in++;
    }
    d->point -= in - 1;
    uint64_t mask = (1UL << k) - 1;
    while (in < d->len || rest > 0) {
        int digit = rest >> k;
        rest = (rest & mask) * 10 + (in < d->len ? d->digit[in] : 0);
        in++;
        if (out < MAX_DIGITS) d->digit[out++] = digit;
        else if (digit)       d->more = 1;
    }
    d->len = out;
    trim(d);
}

// Multiply by 2 to the power of k, k <= 59
static void shift_left(struct decimal *d, int k)
{
    uint8_t front[20];
    int n = 0;
    uint64_t carry = 0;
    for (int i = d->len - 1; i >= 0; i--) {
        carry += (uint64_t)d->digit[i] << k;
        d->digit[i] = carry % 10;
        carry /= 10;
    }
    for (; carry > 0; carry /= 10) front[n++] = carry % 10;

    // New digits in front, what no longer fits is dropped at the end
    int keep = d->len + n > MAX_DIGITS ? MAX_DIGITS - n : d->len;
    for (int i = keep; i < d->len; i++)
        if (d->digit[i]) d->more = 1;
    memmove(d->digit + n, d->digit, keep);
    for (int i = 0; i < n; i++) d->digit[i] = front[n - 1 - i];
    d->len = keep + n;
    d->point += n;
    trim(d);
}

// Integer part, rounded
static uint64_t to_integer(const struct decimal *d)
{
    uint64_t n = 0;
    for (int i = 0; i < d->point; i++)
        n = n * 10 + (i < d->len ? d->digit[i] : 0);
    int p = d->point;
    if (p < 0 || p >= d->len) return n;
    if (d->digit[p] == 5 && p + 1 == d->len && !d->more) return n + (n & 1);
    return n + (d->digit[p] >= 5);
}

static double to_double(struct decimal *d)
{
    if (d->len == 0 || d->point < -330) return 0;
    if (d->point > 310) return HUGE_VAL;

    // Bring it into the range from 0.5 to 1 with powers of two
    int e = 0;
    while (d->point > 0) {
        int k = d->point > 17 ? 59 : d->point > 1 ? 3 * (d->point - 1) : 1;
        shift_right(d, k);
        e += k;
    }
    while (d->point < 0 || d->digit[0] < 5) {
        int k = d->point < -17 ? 59 : d->point < 0 ? 3 * -d->point : 1;
        shift_left(d, k);
        e -= k;
    }
    // Very small numbers have fewer than 53 bits
    int bits = e < -1021 ? 53 - (-1021 - e) : 53;
    if (bits < 0) return 0;
    if (bits > 0) shift_left(d, bits);
    return ldexp((double)to_integer(d), e - bits);
}

static int word(const char *s, const char *what)
{
    return strnicmp(s, what, strlen(what)) == 0;
}

double strtod(const char *s, char **end)
{
    static const double powers[] = {    // these are all exact
        1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
        1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22,
    };
    const char *p = s;
    while (isspace((uint8_t)*p)) p++;
    int minus = *p == '-';
    if (*p == '-' || *p == '+') p++;

    if (word(p, "inf") || word(p, "nan")) {
        double r = word(p, "inf") ? HUGE_VAL : NAN;
        p += word(p, "infinity") ? 8 : 3;
        if (end) *end = (char *)p;
        return minus ? -r : r;
    }

    struct decimal d;
    d.len = d.point = d.more = 0;
    int any = 0, dot = 0;
    for (;; p++) {
        if (*p == '.' && !dot) {
            dot = 1;
            continue;
        }
        if (!isdigit((uint8_t)*p)) break;
        any = 1;
        int digit = *p - '0';
        if (d.len == 0 && digit == 0) {         // leading zero
            d.point -= dot;
            continue;
        }
        if (d.len < MAX_DIGITS) d.digit[d.len++] = digit;
        else if (digit)         d.more = 1;
        d.point += !dot;
    }
    if (!any) {
        if (end) *end = (char *)s;
        return 0;
    }
    if (*p == 'e' || *p == 'E') {
        const char *q = p + 1;
        int down = *q == '-', n = 0;
        if (*q == '-' || *q == '+') q++;
        if (isdigit((uint8_t)*q)) {
            for (; isdigit((uint8_t)*q); q++)
                if (n < 100000) n = n * 10 + *q - '0';
            d.point += down ? -n : n;
            p = q;
        }
    }
    if (end) *end = (char *)p;
    trim(&d);
    if (d.len == 0) return minus ? -0.0 : 0.0;

    // With up to 15 digits and a small exponent a single operation is already
    // rounded correctly. These are almost all numbers
    double r;
    int e = d.point - d.len;
    if (d.len <= 15 && !d.more && e >= -22 && e <= 22) {
        long n = 0;
        for (int i = 0; i < d.len; i++) n = n * 10 + d.digit[i];
        r = e < 0 ? (double)n / powers[-e] : (double)n * powers[e];
    } else {
        r = to_double(&d);
        if (r == 0 || isinf(r)) errno = ERANGE;
    }
    return minus ? -r : r;
}

float  strtof(const char *s, char **end) { return (float)strtod(s, end); }
double atof(const char *s)               { return strtod(s, 0); }
