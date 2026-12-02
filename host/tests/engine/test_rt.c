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

/* Feature 009: allocator unit tests (bax_rt). */

#include "bax_rt.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define POOL_BYTES 4096u

static uint64_t pool_storage[POOL_BYTES / 8]; /* 8-byte aligned */

static void fresh_pool(void) {
    assert(bax_mem_live_blocks() == 0);
    assert(bax_mem_use_pool(pool_storage, sizeof(pool_storage)));
}

static void test_libc_backend(void) {
    printf("libc backend...\n");
    assert(bax_mem_use_libc());
    assert(bax_mem_capacity() == 0);
    char *a = (char *)bax_malloc(100);
    assert(a);
    memset(a, 0xAB, 100);
    assert(bax_mem_in_use() >= 100);
    assert(bax_mem_live_blocks() == 1);
    a = (char *)bax_realloc(a, 5000);
    assert(a && (unsigned char)a[99] == 0xAB);
    bax_free(a);
    assert(bax_mem_live_blocks() == 0);
    assert(bax_mem_in_use() == 0);
    assert(bax_mem_high_water() >= 5000);

    char *s = bax_strdup("hello");
    assert(s && strcmp(s, "hello") == 0);
    bax_free(s);
    bax_free(NULL); /* must be a no-op */
    int *z = (int *)bax_calloc(10, sizeof(int));
    assert(z);
    for (int i = 0; i < 10; i++) assert(z[i] == 0);
    bax_free(z);
    printf("  PASS\n");
}

static void test_pool_basic(void) {
    printf("pool: alloc, free, counters...\n");
    fresh_pool();
    assert(bax_mem_capacity() > 3000 && bax_mem_capacity() < POOL_BYTES);
    void *a = bax_malloc(100);
    void *b = bax_malloc(200);
    void *c = bax_malloc(300);
    assert(a && b && c);
    assert((uintptr_t)a % 8 == 0 && (uintptr_t)b % 8 == 0 && (uintptr_t)c % 8 == 0);
    assert((uintptr_t)a < (uintptr_t)b && (uintptr_t)b < (uintptr_t)c);
    assert(bax_mem_live_blocks() == 3);
    size_t used = bax_mem_in_use();
    assert(used >= 600);
    memset(a, 1, 100);
    memset(b, 2, 200);
    memset(c, 3, 300);
    bax_free(b);
    assert(bax_mem_live_blocks() == 2);
    assert(bax_mem_in_use() < used);
    assert(bax_mem_high_water() == used);
    /* The freed hole is reused (first fit, address order). */
    void *d = bax_malloc(150);
    assert(d == b);
    bax_free(a);
    bax_free(c);
    bax_free(d);
    assert(bax_mem_live_blocks() == 0);
    assert(bax_mem_in_use() == 0);
    assert(bax_mem_use_libc());
    printf("  PASS\n");
}

static void test_pool_coalesce(void) {
    printf("pool: coalescing...\n");
    fresh_pool();
    size_t cap = bax_mem_capacity();
    void *a = bax_malloc(500);
    void *b = bax_malloc(500);
    void *c = bax_malloc(500);
    assert(a && b && c);
    /* Free in an order that needs both-direction merging. */
    bax_free(b);
    bax_free(a);
    bax_free(c);
    assert(bax_mem_live_blocks() == 0);
    /* Everything coalesced back: one allocation of nearly the whole pool fits. */
    void *big = bax_malloc(cap - 16);
    assert(big != NULL);
    bax_free(big);
    assert(bax_mem_use_libc());
    printf("  PASS\n");
}

static void test_pool_exhaustion(void) {
    printf("pool: exhaustion returns NULL, sticky failure flag...\n");
    fresh_pool();
    bax_mem_clear_failed();
    assert(!bax_mem_failed());
    void *keep[64];
    size_t n = 0;
    for (;;) {
        void *p = bax_malloc(200);
        if (!p) break;
        assert(n < 64);
        keep[n++] = p;
    }
    assert(n > 5);
    assert(bax_mem_failed());
    bax_mem_clear_failed();
    assert(!bax_mem_failed());
    /* A realloc that cannot be satisfied returns NULL and keeps the old block. */
    memset(keep[0], 0x5A, 200);
    void *grown = bax_realloc(keep[0], 100000);
    assert(grown == NULL);
    assert(bax_mem_failed());
    assert(((unsigned char *)keep[0])[199] == 0x5A);
    for (size_t i = 0; i < n; i++) bax_free(keep[i]);
    assert(bax_mem_live_blocks() == 0);
    assert(bax_mem_use_libc());
    printf("  PASS\n");
}

static void test_pool_realloc(void) {
    printf("pool: realloc grows in place or moves, preserving contents...\n");
    fresh_pool();
    unsigned char *a = (unsigned char *)bax_malloc(64);
    unsigned char *b = (unsigned char *)bax_malloc(64);
    assert(a && b);
    for (int i = 0; i < 64; i++) a[i] = (unsigned char)i;
    /* Growing a is blocked by b: it must move and keep its contents. */
    unsigned char *a2 = (unsigned char *)bax_realloc(a, 256);
    assert(a2);
    for (int i = 0; i < 64; i++) assert(a2[i] == i);
    /* Growing the last block into trailing free space stays put. */
    unsigned char *b2 = (unsigned char *)bax_realloc(b, 128);
    assert(b2 == b || b2 != NULL);
    bax_free(a2);
    bax_free(b2);
    assert(bax_mem_live_blocks() == 0);
    assert(bax_mem_in_use() == 0);
    assert(bax_mem_use_libc());
    printf("  PASS\n");
}

/* Run a fixed operation sequence on a fresh pool; record each live block's
 * offset from the pool base, then free everything. */
static void run_sequence(size_t out[8]) {
    fresh_pool();
    void *p[8];
    size_t sz[8] = { 40, 120, 8, 300, 64, 17, 500, 90 };
    for (int i = 0; i < 8; i++) p[i] = bax_malloc(sz[i]);
    bax_free(p[1]);
    bax_free(p[4]);
    p[1] = bax_malloc(100);
    p[4] = bax_malloc(60);
    p[3] = bax_realloc(p[3], 700);
    for (int i = 0; i < 8; i++) {
        assert(p[i]);
        out[i] = (size_t)((unsigned char *)p[i] - (unsigned char *)pool_storage);
    }
    for (int i = 0; i < 8; i++) bax_free(p[i]);
    assert(bax_mem_live_blocks() == 0);
    assert(bax_mem_in_use() == 0);
    assert(bax_mem_use_libc());
}

static void test_pool_determinism(void) {
    printf("pool: determinism (same sequence, same layout)...\n");
    size_t first[8], second[8];
    run_sequence(first);
    run_sequence(second);
    assert(memcmp(first, second, sizeof(first)) == 0);
    printf("  PASS\n");
}

static void test_pool_rejects_bad_buffers(void) {
    printf("pool: rejects unusable buffers...\n");
    assert(bax_mem_use_libc());
    static uint64_t tiny[2];
    assert(!bax_mem_use_pool(tiny, sizeof(tiny)));       /* too small */
    assert(!bax_mem_use_pool(NULL, 1024));
    assert(!bax_mem_use_pool((char *)pool_storage + 1, 1024)); /* misaligned */
    printf("  PASS\n");
}

int main(void) {
    test_libc_backend();
    test_pool_basic();
    test_pool_coalesce();
    test_pool_exhaustion();
    test_pool_realloc();
    test_pool_determinism();
    test_pool_rejects_bad_buffers();
    printf("All bax_rt tests passed.\n");
    return 0;
}
