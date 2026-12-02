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
 * Song-engine allocator (feature 009). See bax_rt.h.
 *
 * Every block carries a header { payload size, state } so both backends can
 * report exact payload usage. The header is two uint32_t (8 bytes) on every
 * platform, so a pool of N bytes holds the same blocks on the host and on the
 * FM-1 and measurements transfer; payloads are 8-byte aligned.
 *
 * Pool layout: [hdr][payload][hdr][payload]... covering the whole buffer.
 * Allocation is first-fit in address order; free coalesces with the following
 * free block and, via a forward sweep, with the preceding one. All payload
 * sizes are rounded up to a multiple of sizeof(bax_hdr_t).
 */

#include "bax_rt.h"

#include "bax_libc.h" /* mem* declarations in freestanding builds */

/* The libc backend needs malloc/free/realloc. The firmware has no C library, so
 * freestanding builds compile it out: until a pool is installed with
 * bax_mem_use_pool every allocation fails. */
#ifndef BAX_FREESTANDING
#include <stdlib.h>
#include <string.h>
#endif

typedef struct {
    uint32_t size;  /* payload bytes (rounded); pools are < 4 GiB */
    uint32_t state; /* BLK_* */
} bax_hdr_t;

enum { BLK_FREE = 0xF4EE, BLK_USED = 0x05ED };

#define HDR sizeof(bax_hdr_t)

static struct {
    unsigned char *pool;
    size_t pool_len;
    size_t in_use;     /* payload bytes live */
    size_t high_water; /* max of in_use */
    size_t live;       /* live blocks */
    bool failed;       /* sticky: an allocation returned NULL since the last clear */
} g;

static size_t round_up(size_t n) {
    if (n == 0) n = 1;
    return (n + HDR - 1) & ~(HDR - 1);
}

static void note_alloc(size_t payload) {
    g.in_use += payload;
    g.live++;
    if (g.in_use > g.high_water) g.high_water = g.in_use;
}

static void note_free(size_t payload) {
    g.in_use -= payload;
    g.live--;
}

static bax_hdr_t *hdr_of(void *p) { return (bax_hdr_t *)((unsigned char *)p - HDR); }

static bax_hdr_t *next_hdr(bax_hdr_t *h) {
    unsigned char *n = (unsigned char *)h + HDR + h->size;
    return n < g.pool + g.pool_len ? (bax_hdr_t *)n : NULL;
}

/* ---- pool backend ---- */

static void pool_coalesce(void) {
    bax_hdr_t *h = (bax_hdr_t *)g.pool;
    while (h) {
        bax_hdr_t *n = next_hdr(h);
        if (n && h->state == BLK_FREE && n->state == BLK_FREE) {
            h->size += HDR + n->size;
            continue; /* re-check against the new neighbour */
        }
        h = n;
    }
}

static void *pool_alloc(size_t n) {
    size_t need = round_up(n);
    for (bax_hdr_t *h = (bax_hdr_t *)g.pool; h; h = next_hdr(h)) {
        if (h->state != BLK_FREE || h->size < need) continue;
        size_t spare = h->size - need;
        if (spare >= HDR + HDR) { /* split: keep a usable remainder */
            bax_hdr_t *rest = (bax_hdr_t *)((unsigned char *)h + HDR + need);
            rest->size = spare - HDR;
            rest->state = BLK_FREE;
            h->size = need;
        }
        h->state = BLK_USED;
        note_alloc(h->size);
        return (unsigned char *)h + HDR;
    }
    return NULL;
}

static void pool_free(void *p) {
    bax_hdr_t *h = hdr_of(p);
    if (h->state != BLK_USED) return; /* double free / foreign pointer: ignore */
    note_free(h->size);
    h->state = BLK_FREE;
    pool_coalesce();
}

static void *pool_realloc(void *p, size_t n) {
    bax_hdr_t *h = hdr_of(p);
    size_t need = round_up(n);
    if (need <= h->size) {
        return p; /* never shrinks in place: keeps layout deterministic and simple */
    }
    /* Grow into following free blocks when they are contiguous. */
    bax_hdr_t *nx = next_hdr(h);
    size_t avail = h->size;
    for (bax_hdr_t *q = nx; q && q->state == BLK_FREE && avail < need; q = next_hdr(q)) {
        avail += HDR + q->size;
    }
    if (avail >= need) {
        size_t old = h->size;
        while (h->size < need) {
            bax_hdr_t *q = next_hdr(h);
            h->size += HDR + q->size;
        }
        size_t spare = h->size - need;
        if (spare >= HDR + HDR) {
            bax_hdr_t *rest = (bax_hdr_t *)((unsigned char *)h + HDR + need);
            rest->size = spare - HDR;
            rest->state = BLK_FREE;
            h->size = need;
        }
        g.in_use += h->size - old;
        if (g.in_use > g.high_water) g.high_water = g.in_use;
        return p;
    }
    void *q = pool_alloc(n);
    if (!q) return NULL;
    memcpy(q, p, h->size);
    pool_free(p);
    return q;
}

/* ---- libc backend ---- */

#ifdef BAX_FREESTANDING
static void *libc_alloc(size_t n) {
    (void)n;
    return NULL; /* no C library: a pool must be installed first */
}
static void libc_free(void *p) { (void)p; }
static void *libc_realloc(void *p, size_t n) {
    (void)p;
    (void)n;
    return NULL;
}
#else
static void *libc_alloc(size_t n) {
    size_t need = round_up(n);
    bax_hdr_t *h = (bax_hdr_t *)malloc(HDR + need);
    if (!h) return NULL;
    h->size = need;
    h->state = BLK_USED;
    note_alloc(need);
    return (unsigned char *)h + HDR;
}

static void libc_free(void *p) {
    bax_hdr_t *h = hdr_of(p);
    note_free(h->size);
    h->state = BLK_FREE;
    free(h);
}

static void *libc_realloc(void *p, size_t n) {
    bax_hdr_t *h = hdr_of(p);
    size_t need = round_up(n);
    if (need <= h->size) return p;
    size_t old = h->size;
    bax_hdr_t *nh = (bax_hdr_t *)realloc(h, HDR + need);
    if (!nh) return NULL;
    nh->size = need;
    g.in_use += need - old;
    if (g.in_use > g.high_water) g.high_water = g.in_use;
    return (unsigned char *)nh + HDR;
}
#endif /* BAX_FREESTANDING */

/* ---- public API ---- */

#define BAX_MAX_BLOCK 0x7FFFFFF0u /* block sizes are stored in 32 bits */

void *bax_malloc(size_t n) {
    void *p = n > BAX_MAX_BLOCK ? NULL : g.pool ? pool_alloc(n) : libc_alloc(n);
    if (!p) g.failed = true;
    return p;
}

void *bax_calloc(size_t count, size_t size) {
    if (size != 0 && count > (size_t)-1 / size) return NULL;
    size_t total = count * size;
    void *p = bax_malloc(total);
    if (p) memset(p, 0, total);
    return p;
}

void *bax_realloc(void *p, size_t n) {
    if (!p) return bax_malloc(n);
    void *q = n > BAX_MAX_BLOCK ? NULL : g.pool ? pool_realloc(p, n) : libc_realloc(p, n);
    if (!q) g.failed = true;
    return q;
}

void bax_free(void *p) {
    if (!p) return;
    if (g.pool) pool_free(p);
    else libc_free(p);
}

char *bax_strdup(const char *s) {
    if (!s) return NULL;
    size_t len = strlen(s) + 1;
    char *copy = (char *)bax_malloc(len);
    if (copy) memcpy(copy, s, len);
    return copy;
}

bool bax_mem_use_pool(void *buf, size_t len) {
    if (!buf || ((size_t)buf & (HDR - 1)) != 0 || len < HDR * 4 || g.live != 0) {
        return false;
    }
    len &= ~(HDR - 1);
    memset(&g, 0, sizeof(g));
    g.pool = (unsigned char *)buf;
    g.pool_len = len;
    bax_hdr_t *first = (bax_hdr_t *)g.pool;
    first->size = len - HDR;
    first->state = BLK_FREE;
    return true;
}

bool bax_mem_use_libc(void) {
    if (g.live != 0) return false;
    memset(&g, 0, sizeof(g));
    return true;
}

size_t bax_mem_in_use(void) { return g.in_use; }
size_t bax_mem_high_water(void) { return g.high_water; }
void bax_mem_reset_high_water(void) { g.high_water = g.in_use; }
size_t bax_mem_capacity(void) { return g.pool ? g.pool_len - HDR : 0; }
size_t bax_mem_live_blocks(void) { return g.live; }
bool bax_mem_failed(void) { return g.failed; }
void bax_mem_clear_failed(void) { g.failed = false; }
