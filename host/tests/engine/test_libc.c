/*
 * Copyright 2026 BeatBax FM-1 Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * Feature 009: bax_libc against the system C library on edge inputs.
 * This file is a hosted test, so it uses the real headers directly and calls
 * the bax_* functions by name (it does not define BAX_FREESTANDING).
 */

#include "bax_libc.h"
#include "bax_rt.h"

/* These tests deliberately truncate to compare against libc. */
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wformat-truncation"
#pragma GCC diagnostic ignored "-Wstringop-truncation"
#endif

#include <assert.h>
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int sign(int v) { return (v > 0) - (v < 0); }

static void test_strings(void) {
    printf("string functions...\n");
    const char *s[] = { "", "a", "abc", "abd", "ab", "ABC", "a b", "\xE9x", "same", "same" };
    size_t n = sizeof(s) / sizeof(s[0]);
    for (size_t i = 0; i < n; i++) {
        assert(bax_strlen(s[i]) == strlen(s[i]));
        for (size_t j = 0; j < n; j++) {
            assert(sign(bax_strcmp(s[i], s[j])) == sign(strcmp(s[i], s[j])));
            for (size_t k = 0; k < 5; k++) {
                assert(sign(bax_strncmp(s[i], s[j], k)) == sign(strncmp(s[i], s[j], k)));
            }
            assert(bax_strstr(s[i], s[j]) == strstr(s[i], s[j]));
        }
        for (int c = 0; c < 256; c += 7) {
            assert(bax_strchr(s[i], c) == strchr(s[i], c));
        }
        assert(bax_strchr(s[i], 0) == strchr(s[i], 0));
    }
    char a[8], b[8];
    memset(a, 'x', sizeof(a));
    memset(b, 'x', sizeof(b));
    bax_strncpy(a, "hi", 6);
    strncpy(b, "hi", 6);
    assert(memcmp(a, b, sizeof(a)) == 0); /* pads with NULs, leaves the tail */
    bax_strncpy(a, "toolongvalue", 4);
    strncpy(b, "toolongvalue", 4);
    assert(memcmp(a, b, sizeof(a)) == 0); /* no terminator when truncated */
    printf("  PASS\n");
}

static void test_ctype(void) {
    printf("ctype functions...\n");
    for (int c = 0; c < 128; c++) {
        assert((bax_isalnum(c) != 0) == (isalnum(c) != 0));
        assert((bax_isalpha(c) != 0) == (isalpha(c) != 0));
        assert((bax_isdigit(c) != 0) == (isdigit(c) != 0));
        assert(bax_toupper(c) == toupper(c));
    }
    printf("  PASS\n");
}

static void test_strtol(void) {
    printf("strtol / atoi...\n");
    const char *in[] = { "0", "7", "-7", "+42", "  15x", "abc", "", "-", "+", "12,34", "007", "-0",
                         "2147483647", "-2147483648", "99999999999999999999",
                         "-99999999999999999999", "  \t-3 ", "1.9" };
    for (size_t i = 0; i < sizeof(in) / sizeof(in[0]); i++) {
        char *e1 = NULL, *e2 = NULL;
        long a = bax_strtol(in[i], &e1, 10);
        long b = strtol(in[i], &e2, 10);
        if (a != b || e1 != e2) {
            printf("  mismatch for \"%s\": bax=%ld/%td libc=%ld/%td\n", in[i], a,
                   (ptrdiff_t)(e1 - in[i]), b, (ptrdiff_t)(e2 - in[i]));
        }
        assert(a == b);
        assert(e1 == e2);
        /* atoi's overflow behaviour is undefined in C; compare only in-range values. */
        if (b != LONG_MAX && b != LONG_MIN) assert(bax_atoi(in[i]) == atoi(in[i]));
    }
    printf("  PASS\n");
}

static void test_snprintf(void) {
    printf("snprintf...\n");
    char x[64], y[64];
    int n1, n2;

#define CHECK(size, fmt, ...)                                              \
    do {                                                                   \
        memset(x, 'Q', sizeof(x));                                         \
        memset(y, 'Q', sizeof(y));                                         \
        n1 = bax_snprintf(x, size, fmt, __VA_ARGS__);                      \
        n2 = snprintf(y, size, fmt, __VA_ARGS__);                          \
        assert(n1 == n2);                                                  \
        assert(memcmp(x, y, sizeof(x)) == 0);                              \
    } while (0)

    CHECK(64, "%s", "hello");
    CHECK(64, "%d", 0);
    CHECK(64, "%d", -1);
    CHECK(64, "%d", 2147483647);
    CHECK(64, "%d", -2147483647 - 1);
    CHECK(64, "%u", 4294967295u);
    CHECK(64, "%c%c", 'a', 'b');
    CHECK(64, "ch %d: '%s' (%d..%d)", 3, "name", 1, 4);
    CHECK(64, "100%% %s", "done");
    CHECK(64, "%zu", (size_t)123456);
    CHECK(64, "%s=%d", "", 5);
    /* truncation: return value is the untruncated length, output NUL-terminated */
    CHECK(5, "%s", "truncated string");
    CHECK(1, "%s", "x");
    CHECK(8, "%d-%d", 12345, 67890);
    /* size 0 only counts */
    n1 = bax_snprintf(NULL, 0, "%s%d", "abc", 42);
    n2 = snprintf(NULL, 0, "%s%d", "abc", 42);
    assert(n1 == n2 && n1 == 5);
#undef CHECK
    printf("  PASS\n");
}

static void test_decimal(void) {
    printf("decimal parsing...\n");
    /* duty: x1000, half-up */
    assert(bax_decimal_scaled("12.5", 1000, true) == 12500);
    assert(bax_decimal_scaled("25", 1000, true) == 25000);
    assert(bax_decimal_scaled("50.0", 1000, true) == 50000);
    assert(bax_decimal_scaled("75", 1000, true) == 75000);
    assert(bax_decimal_scaled("12.5555", 1000, true) == 12556);
    assert(bax_decimal_scaled("0.0005", 1000, true) == 1);
    assert(bax_decimal_scaled("0.0004", 1000, true) == 0);
    assert(bax_decimal_scaled("abc", 1000, true) == 0);
    assert(bax_decimal_scaled("", 1000, true) == 0);
    /* bend: Q16, truncating toward zero */
    assert(bax_decimal_scaled("1", 65536, false) == 65536);
    assert(bax_decimal_scaled("+0.5", 65536, false) == 32768);
    assert(bax_decimal_scaled("-0.5", 65536, false) == -32768);
    assert(bax_decimal_scaled("-12", 65536, false) == -12 * 65536);
    assert(bax_decimal_scaled("0.1", 65536, false) == 6553); /* floor(6553.6) */
    assert(bax_decimal_scaled("-0.1", 65536, false) == -6553);
    assert(bax_decimal_scaled("2,linear", 65536, false) == 2 * 65536); /* stops at ',' */
    /* seconds to ms */
    assert(bax_decimal_scaled("0.3", 1000, false) == 300);
    assert(bax_decimal_scaled("1.001", 1000, false) == 1001);
    assert(bax_decimal_scaled("0.0005", 1000, false) == 0);
    /* agrees with the old atof path on benign inputs */
    const char *vals[] = { "0.5", "1.25", "-2.75", "3", "0.125", "7.5", "-0.25" };
    for (size_t i = 0; i < sizeof(vals) / sizeof(vals[0]); i++) {
        assert(bax_decimal_scaled(vals[i], 65536, false) == (int64_t)(atof(vals[i]) * 65536.0));
    }
    printf("  PASS\n");
}

static void test_udivmod64(void) {
    printf("64-bit divide helper...\n");
    uint64_t rem = 99;
    assert(bax_udivmod64(0, 7, &rem) == 0 && rem == 0);
    assert(bax_udivmod64(100, 7, &rem) == 14 && rem == 2);
    assert(bax_udivmod64(100, 7, NULL) == 14);
    assert(bax_udivmod64(5, 0, &rem) == 0 && rem == 0); /* d == 0 is defined, not a trap */
    assert(bax_udivmod64(UINT64_MAX, 1, &rem) == UINT64_MAX && rem == 0);
    assert(bax_udivmod64(UINT64_MAX, UINT64_MAX, &rem) == 1 && rem == 0);
    assert(bax_udivmod64(UINT64_MAX - 1, UINT64_MAX, &rem) == 0 && rem == UINT64_MAX - 1);
    /* deterministic pseudo-random sweep against the host divider */
    uint64_t x = 0x9E3779B97F4A7C15ull;
    for (int i = 0; i < 20000; i++) {
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        uint64_t n = x;
        uint64_t d = (x >> (i % 60)) | 1u;
        assert(bax_udivmod64(n, d, &rem) == n / d);
        assert(rem == n % d);
    }
    printf("  PASS\n");
}

typedef struct {
    int key;
    int tag;
} item_t;

static int cmp_key(const void *a, const void *b) {
    return ((const item_t *)a)->key - ((const item_t *)b)->key;
}

static void test_stable_sort(void) {
    printf("stable sort...\n");
    enum { N = 1000 };
    item_t v[N];
    unsigned seed = 12345u;
    for (int i = 0; i < N; i++) {
        seed = seed * 1103515245u + 12345u;
        v[i].key = (int)((seed >> 16) % 16u); /* many ties */
        v[i].tag = i;
    }
    assert(bax_stable_sort(v, N, sizeof(item_t), cmp_key));
    for (int i = 1; i < N; i++) {
        assert(v[i - 1].key <= v[i].key);
        if (v[i - 1].key == v[i].key) assert(v[i - 1].tag < v[i].tag); /* stability */
    }
    /* trivial sizes */
    assert(bax_stable_sort(v, 0, sizeof(item_t), cmp_key));
    assert(bax_stable_sort(v, 1, sizeof(item_t), cmp_key));
    /* allocation failure leaves the array untouched and reports it */
    static uint64_t tiny[8]; /* 64 bytes: scratch for 8 items (64 bytes) cannot fit */
    item_t w[8];
    for (int i = 0; i < 8; i++) {
        w[i].key = 8 - i;
        w[i].tag = i;
    }
    assert(bax_mem_use_pool(tiny, sizeof(tiny)));
    assert(!bax_stable_sort(w, 8, sizeof(item_t), cmp_key));
    assert(w[0].key == 8 && w[7].key == 1);
    assert(bax_mem_use_libc());
    printf("  PASS\n");
}

int main(void) {
    test_strings();
    test_ctype();
    test_strtol();
    test_snprintf();
    test_decimal();
    test_udivmod64();
    test_stable_sort();
    printf("All bax_libc tests passed.\n");
    return 0;
}
