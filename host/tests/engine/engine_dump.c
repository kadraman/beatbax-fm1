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
 * Feature 009 engine fingerprint tool.
 *
 * For each `.bax` argument: parse, write canonical text, compile the song blob
 * at the device rate (44118 Hz), and print one deterministic line:
 *
 *   OK <path> canon=<len>:<fnv> blob=<events>/<total_frames>/<scale>:<fnv>
 *   REFUSED <path> <stage>: (<construct>) <message>
 *
 * `host/tests/engine/golden.txt` holds the output captured from the
 * pre-feature-009 engine. Every engine build (libc allocator, device pool
 * allocator, freestanding libc shim) MUST reproduce it byte for byte.
 * The fingerprints come from gb_fingerprint.c, the same code the on-device
 * self-test (firmware/app/engine_selftest.c) uses.
 *
 * Usage: engine_dump [--pool <bytes>] <song.bax> ...
 */

#include "bax_rt.h"
#include "gb_embed.h"
#include "gb_fingerprint.h"
#include "gb_stream.h"
#include "song_parse.h"
#include "song_write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEVICE_RATE 44118u

static char *read_all(const char *path, size_t *len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz < 0) {
        fclose(fp);
        return NULL;
    }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(fp);
        return NULL;
    }
    size_t rd = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    buf[rd] = '\0';
    *len = rd;
    return buf;
}

static int dump_one(const char *path) {
    size_t len = 0;
    char *text = read_all(path, &len);
    if (!text) {
        printf("REFUSED %s io: cannot read file\n", path);
        return 1;
    }

    bax_song_t song;
    bax_error_t err;
    if (!bax_song_parse(text, len, &song, &err)) {
        printf("REFUSED %s parse: (%s) %s\n", path, err.construct, err.message);
        free(text);
        return 0;
    }
    free(text);

    char *canon = NULL;
    size_t canon_len = 0;
    if (!bax_song_write_alloc(&song, &canon, &canon_len)) {
        printf("REFUSED %s write: canonical write failed\n", path);
        bax_song_free(&song);
        return 1;
    }
    uint32_t canon_h = gb_fingerprint_text(canon, canon_len);
    bax_free(canon);

    gb_song_blob_t blob;
    char errbuf[256];
    if (!gb_blob_build(&song, DEVICE_RATE, &blob, errbuf, sizeof(errbuf))) {
        printf("REFUSED %s compile: %s\n", path, errbuf);
        bax_song_free(&song);
        return 0;
    }
    printf("OK %s canon=%u:%08x blob=%u/%u/%u:%08x\n", path, (unsigned)canon_len, canon_h,
           (unsigned)blob.event_count, (unsigned)blob.total_frames, (unsigned)blob.scale,
           gb_fingerprint_blob(&blob));
    gb_blob_free(&blob);
    bax_song_free(&song);
    return 0;
}

int main(int argc, char **argv) {
    int first = 1;
    static unsigned char *pool;
    if (argc >= 3 && strcmp(argv[1], "--pool") == 0) {
        size_t n = (size_t)strtoul(argv[2], NULL, 10);
        pool = (unsigned char *)malloc(n);
        if (!pool || !bax_mem_use_pool(pool, n)) {
            fprintf(stderr, "cannot install pool of %zu bytes\n", n);
            return 2;
        }
        first = 3;
    }
    int rc = 0;
    for (int i = first; i < argc; i++) {
        rc |= dump_one(argv[i]);
    }
    return rc;
}
