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

/* Standard-library subset for the song engine (feature 009). See bax_libc.h. */

#include "bax_libc.h"
#include "bax_rt.h"

size_t bax_strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

int bax_strcmp(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int bax_strncmp(const char *a, const char *b, size_t n) {
    while (n && *a && *a == *b) {
        a++;
        b++;
        n--;
    }
    if (n == 0) return 0;
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

char *bax_strchr(const char *s, int c) {
    char ch = (char)c;
    for (;; s++) {
        if (*s == ch) return (char *)s;
        if (*s == '\0') return NULL;
    }
}

char *bax_strstr(const char *hay, const char *needle) {
    if (!*needle) return (char *)hay;
    for (; *hay; hay++) {
        const char *h = hay;
        const char *n = needle;
        while (*h && *n && *h == *n) {
            h++;
            n++;
        }
        if (!*n) return (char *)hay;
    }
    return NULL;
}

char *bax_strncpy(char *dst, const char *src, size_t n) {
    size_t i = 0;
    for (; i < n && src[i]; i++) dst[i] = src[i];
    for (; i < n; i++) dst[i] = '\0';
    return dst;
}

static int is_space(int c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

long bax_strtol(const char *s, char **end, int base) {
    const char *p = s;
    (void)base; /* the engine only parses base 10 */
    while (is_space((unsigned char)*p)) p++;
    bool neg = false;
    if (*p == '+' || *p == '-') {
        neg = (*p == '-');
        p++;
    }
    if (*p < '0' || *p > '9') {
        if (end) *end = (char *)s;
        return 0;
    }
    const unsigned long lmax = ~0UL >> 1;
    unsigned long limit = neg ? lmax + 1UL : lmax;
    unsigned long v = 0;
    bool over = false;
    while (*p >= '0' && *p <= '9') {
        unsigned d = (unsigned)(*p - '0');
        if (!over) {
            if (v > (limit - d) / 10UL) over = true;
            else v = v * 10UL + d;
        }
        p++;
    }
    if (end) *end = (char *)p;
    if (over) v = limit;
    return neg ? (long)(0UL - v) : (long)v;
}

int bax_atoi(const char *s) { return (int)bax_strtol(s, NULL, 10); }

int bax_isdigit(int c) { return c >= '0' && c <= '9'; }
int bax_isalpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
int bax_isalnum(int c) { return bax_isdigit(c) || bax_isalpha(c); }
int bax_toupper(int c) { return (c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c; }

/* ---- formatted output ---- */

typedef struct {
    char *buf;
    size_t size; /* total capacity including the terminator slot; 0 = count only */
    size_t len;  /* characters produced so far (may exceed size) */
} out_t;

static void out_ch(out_t *o, char c) {
    if (o->size && o->len + 1 < o->size) o->buf[o->len] = c;
    o->len++;
}

static void out_str(out_t *o, const char *s) {
    while (*s) out_ch(o, *s++);
}

static void out_u(out_t *o, uint64_t v) {
    char tmp[24];
    size_t n = 0;
    do {
        tmp[n++] = (char)('0' + (unsigned)(v % 10u));
        v /= 10u;
    } while (v);
    while (n) out_ch(o, tmp[--n]);
}

int bax_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap) {
    out_t o = { buf, size, 0 };
    for (const char *f = fmt; *f; f++) {
        if (*f != '%') {
            out_ch(&o, *f);
            continue;
        }
        f++;
        bool zsize = false;
        if (*f == 'z') {
            zsize = true;
            f++;
        }
        switch (*f) {
            case 's': {
                const char *s = va_arg(ap, const char *);
                out_str(&o, s ? s : "(null)");
                break;
            }
            case 'd': {
                int v = va_arg(ap, int);
                if (v < 0) {
                    out_ch(&o, '-');
                    out_u(&o, (uint64_t)0 - (uint64_t)(int64_t)v);
                } else {
                    out_u(&o, (uint64_t)v);
                }
                break;
            }
            case 'u':
                if (zsize) out_u(&o, (uint64_t)va_arg(ap, size_t));
                else out_u(&o, (uint64_t)va_arg(ap, unsigned));
                break;
            case 'c':
                out_ch(&o, (char)va_arg(ap, int));
                break;
            case '%':
                out_ch(&o, '%');
                break;
            case '\0':
                f--; /* dangling '%' at end of format */
                out_ch(&o, '%');
                break;
            default: /* unsupported conversion: emit verbatim so it is visible */
                out_ch(&o, '%');
                if (zsize) out_ch(&o, 'z');
                out_ch(&o, *f);
                break;
        }
    }
    if (size) o.buf[o.len < size ? o.len : size - 1] = '\0';
    return (int)o.len;
}

int bax_snprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = bax_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}

/* ---- decimal ---- */

int64_t bax_decimal_scaled(const char *s, int32_t mul, bool round_half_up) {
    while (is_space((unsigned char)*s)) s++;
    bool neg = false;
    if (*s == '+' || *s == '-') {
        neg = (*s == '-');
        s++;
    }
    int64_t whole = 0;
    while (*s >= '0' && *s <= '9') {
        if (whole < (int64_t)1 << 40) whole = whole * 10 + (*s - '0');
        s++;
    }
    int64_t frac = 0;
    int64_t scale = 1;
    if (*s == '.') {
        s++;
        int nd = 0;
        while (*s >= '0' && *s <= '9') {
            if (nd < 9) {
                frac = frac * 10 + (*s - '0');
                scale *= 10;
                nd++;
            }
            s++;
        }
    }
    int64_t mag = whole * mul;
    int64_t num = frac * mul; /* >= 0: mul is a positive scale factor */
    uint64_t rem = 0;
    mag += (int64_t)bax_udivmod64((uint64_t)num, (uint64_t)scale, &rem);
    if (round_half_up && (int64_t)rem * 2 >= scale) mag++;
    return neg ? -mag : mag;
}

/* Restoring shift-subtract division: no compiler runtime helper (__udivdi3 and
 * friends are not linkable from flash on the device; see firmware/app/div64.c). */
uint64_t bax_udivmod64(uint64_t n, uint64_t d, uint64_t *rem) {
    uint64_t q = 0, r = 0;
    if (d == 0) {
        if (rem) *rem = 0;
        return 0;
    }
    for (int i = 63; i >= 0; i--) {
        r = (r << 1) | ((n >> (unsigned)i) & 1u);
        if (r >= d) {
            r -= d;
            q |= (uint64_t)1 << (unsigned)i;
        }
    }
    if (rem) *rem = r;
    return q;
}

/* ---- stable sort ---- */

bool bax_stable_sort(void *base, size_t n, size_t size,
                     int (*cmp)(const void *, const void *)) {
    if (n < 2) return true;
    unsigned char *a = (unsigned char *)base;
    unsigned char *tmp = (unsigned char *)bax_malloc(n * size);
    if (!tmp) return false;
    unsigned char *src = a;
    unsigned char *dst = tmp;
    for (size_t width = 1; width < n; width *= 2) {
        for (size_t lo = 0; lo < n; lo += 2 * width) {
            size_t mid = lo + width < n ? lo + width : n;
            size_t hi = lo + 2 * width < n ? lo + 2 * width : n;
            size_t i = lo, j = mid, k = lo;
            while (i < mid && j < hi) {
                /* take from the right run only when strictly smaller: stable */
                if (cmp(src + j * size, src + i * size) < 0) {
                    memcpy(dst + (k++) * size, src + (j++) * size, size);
                } else {
                    memcpy(dst + (k++) * size, src + (i++) * size, size);
                }
            }
            while (i < mid) memcpy(dst + (k++) * size, src + (i++) * size, size);
            while (j < hi) memcpy(dst + (k++) * size, src + (j++) * size, size);
        }
        unsigned char *t = src;
        src = dst;
        dst = t;
    }
    if (src != a) memcpy(a, src, n * size);
    bax_free(tmp);
    return true;
}
