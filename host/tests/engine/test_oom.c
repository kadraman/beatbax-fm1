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
 * Feature 009 (US2): bounded, refusing memory behaviour.
 *
 *  - Undersized pools refuse with BAX_ERR_OUT_OF_MEMORY (parse) or a named
 *    "song exceeds device memory" reason (compile / write) and leave zero live
 *    blocks, at EVERY pool size from tiny up to comfortable.
 *  - Repeated parse/free cycles return pool usage to zero with a stable
 *    high-water mark.
 *  - More than 255 instruments or effects are refused, not truncated.
 */

#include "bax_rt.h"
#include "gb_embed.h"
#include "song_parse.h"
#include "song_write.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RATE 44118u

static char *read_file(const char *path, size_t *len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)sz + 1);
    size_t rd = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    buf[rd] = '\0';
    *len = rd;
    return buf;
}

typedef enum { RES_OK, RES_REFUSED_OOM, RES_REFUSED_OTHER } result_t;

/* parse -> canonical write -> compile, all inside the installed pool. */
static result_t run_pipeline(const char *text, size_t len, char *why, size_t why_len) {
    bax_song_t song;
    bax_error_t err;
    why[0] = '\0';
    if (!bax_song_parse(text, len, &song, &err)) {
        snprintf(why, why_len, "parse: %s", err.message);
        return err.code == BAX_ERR_OUT_OF_MEMORY ? RES_REFUSED_OOM : RES_REFUSED_OTHER;
    }
    char *canon = NULL;
    size_t canon_len = 0;
    bax_mem_clear_failed();
    if (!bax_song_write_alloc(&song, &canon, &canon_len)) {
        bax_song_free(&song);
        snprintf(why, why_len, "write failed");
        /* The only way the writer fails here is allocation. */
        assert(bax_mem_failed());
        return RES_REFUSED_OOM;
    }
    bax_free(canon);
    gb_song_blob_t blob;
    char errbuf[256];
    if (!gb_blob_build(&song, RATE, &blob, errbuf, sizeof(errbuf))) {
        snprintf(why, why_len, "compile: %s", errbuf);
        bax_song_free(&song);
        return strstr(errbuf, "device memory") ? RES_REFUSED_OOM : RES_REFUSED_OTHER;
    }
    gb_blob_free(&blob);
    bax_song_free(&song);
    return RES_OK;
}

static uint64_t *pool_mem;

static void install_pool(size_t bytes) {
    free(pool_mem);
    pool_mem = (uint64_t *)malloc(bytes + 16);
    assert(pool_mem);
    assert(bax_mem_use_pool(pool_mem, bytes & ~(size_t)7));
}

static void drop_pool(void) {
    assert(bax_mem_live_blocks() == 0);
    assert(bax_mem_use_libc());
}

static void test_sweep(const char *path) {
    printf("OOM sweep: %s\n", path);
    size_t len = 0;
    char *text = read_file(path, &len);
    assert(text);

    /* Find the smallest pool that succeeds with a doubling search, then sweep
     * below it in fine steps. */
    size_t ok_size = 0;
    char why[256];
    for (size_t sz = 4096; sz <= (size_t)16 << 20; sz *= 2) {
        install_pool(sz);
        result_t r = run_pipeline(text, len, why, sizeof(why));
        drop_pool();
        if (r == RES_OK) {
            ok_size = sz;
            break;
        }
        assert(r == RES_REFUSED_OOM); /* never any other kind of failure */
    }
    assert(ok_size != 0);
    printf("  smallest passing power-of-two pool: %zu bytes\n", ok_size);

    int refused = 0, passed = 0;
    size_t step = ok_size / 64 ? ok_size / 64 : 64;
    for (size_t sz = step; sz <= ok_size; sz += step) {
        install_pool(sz);
        result_t r = run_pipeline(text, len, why, sizeof(why));
        drop_pool(); /* asserts zero live blocks: no leak on any path */
        if (r == RES_OK) {
            passed++;
        } else {
            assert(r == RES_REFUSED_OOM);
            assert(strstr(why, "device memory") != NULL || strstr(why, "write failed") != NULL);
            refused++;
        }
    }
    printf("  swept %d pool sizes: %d refused cleanly, %d passed\n", refused + passed, refused, passed);
    assert(refused > 0 && passed > 0);
    free(text);
}

static void test_leak_and_highwater(const char *path) {
    printf("parse/free cycles: %s\n", path);
    size_t len = 0;
    char *text = read_file(path, &len);
    assert(text);
    install_pool(2u << 20);
    size_t first_hw = 0;
    char why[256];
    for (int i = 0; i < 25; i++) {
        bax_mem_reset_high_water();
        assert(run_pipeline(text, len, why, sizeof(why)) == RES_OK);
        assert(bax_mem_live_blocks() == 0);
        assert(bax_mem_in_use() == 0);
        if (i == 0) first_hw = bax_mem_high_water();
        assert(bax_mem_high_water() == first_hw); /* deterministic usage */
    }
    printf("  25 cycles: usage returns to 0, high-water stable at %zu bytes\n", first_hw);
    drop_pool();
    free(text);
}

/* Build a minimal playable song with n_inst instruments and n_fx effects. */
static char *make_song(int n_inst, int n_fx, size_t *len) {
    size_t cap = (size_t)(n_inst + n_fx) * 64 + 512;
    char *s = (char *)malloc(cap);
    size_t o = 0;
    o += (size_t)snprintf(s + o, cap - o, "chip gameboy\nbpm 120\n");
    for (int i = 0; i < n_inst; i++) {
        o += (size_t)snprintf(s + o, cap - o, "inst i%d type=pulse1 duty=50 env=gb:12,down,1\n", i);
    }
    for (int i = 0; i < n_fx; i++) {
        o += (size_t)snprintf(s + o, cap - o, "effect e%d = vib:%d,4\n", i, 3 + (i % 5));
    }
    o += (size_t)snprintf(s + o, cap - o, "pat p = C4 D4 E4 F4\nseq s = p\nchannel 1 => inst i0 seq s\n");
    *len = o;
    return s;
}

static void expect_limit(int n_inst, int n_fx, int should_pass, const char *needle) {
    size_t len;
    char *text = make_song(n_inst, n_fx, &len);
    bax_song_t song;
    bax_error_t err;
    assert(bax_song_parse(text, len, &song, &err));
    gb_song_blob_t blob;
    char errbuf[256] = "";
    bool ok = gb_blob_build(&song, RATE, &blob, errbuf, sizeof(errbuf));
    if (should_pass) {
        if (!ok) printf("  unexpected refusal: %s\n", errbuf);
        assert(ok);
        assert(blob.inst_count == n_inst);
        gb_blob_free(&blob);
    } else {
        assert(!ok);
        assert(strstr(errbuf, needle) != NULL);
        assert(strstr(errbuf, "limit 255") != NULL);
        printf("  %d instruments / %d effects refused: \"%s\"\n", n_inst, n_fx, errbuf);
    }
    bax_song_free(&song);
    free(text);
    assert(bax_mem_live_blocks() == 0);
}

static void test_limits(void) {
    printf("index-range limits...\n");
    expect_limit(255, 0, 1, NULL);
    expect_limit(256, 0, 0, "instruments");
    expect_limit(1, 255, 1, NULL);
    expect_limit(1, 256, 0, "effects");
    printf("  PASS\n");
}

int main(void) {
    test_sweep("songs/gameboy/tutorial_groove.bax");
    test_sweep("songs/gameboy/grassland_dash.bax");
    test_leak_and_highwater("songs/gameboy/tutorial_groove.bax");
    test_limits();
    free(pool_mem);
    printf("All OOM and limit tests passed.\n");
    return 0;
}
