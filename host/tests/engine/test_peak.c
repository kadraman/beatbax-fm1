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
 * Feature 009 (US3): the streaming peak scale (gb_peak) must equal the offline
 * whole-song scale (gb_song_peak_scale_q15) exactly, on every fixture and on
 * synthetic songs loud enough to need limiting (scale != 0).
 *
 * Also proves the device compile path (gb_blob_build) bakes that same scale and
 * that the streaming pass allocates nothing proportional to song length.
 *
 * Run from the repository root.
 */

#include "bax_rt.h"
#include "gb_embed.h"
#include "gb_peak.h"
#include "gb_song_render.h"
#include "song_parse.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_nonzero_scales;

static void check_song(const bax_song_t *song, uint32_t rate, const char *label) {
    gb_song_blob_t blob;
    char err[256];
    if (!gb_blob_build(song, rate, &blob, err, sizeof(err))) {
        printf("  %-48s refused (%s)\n", label, err);
        return;
    }
    int32_t offline = gb_song_peak_scale_q15(song, rate);
    int32_t stream = gb_peak_scale_q15(&blob);
    if ((uint32_t)offline != blob.scale || stream != offline) {
        printf("  MISMATCH %s: offline=%d stream=%d baked=%u\n", label, (int)offline, (int)stream,
               (unsigned)blob.scale);
    }
    assert((uint32_t)offline == blob.scale);
    assert(stream == offline);
    if (offline != 0) g_nonzero_scales++;
    printf("  %-48s scale=%d\n", label, (int)offline);
    gb_blob_free(&blob);
}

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

static void test_fixtures(void) {
    printf("fixtures (from golden.txt)...\n");
    size_t glen = 0;
    char *golden = read_file("host/tests/engine/golden.txt", &glen);
    assert(golden);
    int checked = 0;
    for (char *line = strtok(golden, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        if (strncmp(line, "OK ", 3) != 0) continue;
        char path[512];
        if (sscanf(line + 3, "%511s", path) != 1) continue;
        size_t len = 0;
        char *text = read_file(path, &len);
        assert(text);
        bax_song_t song;
        bax_error_t err;
        assert(bax_song_parse(text, len, &song, &err));
        free(text);
        check_song(&song, 44118u, path);
        check_song(&song, 44100u, path);
        bax_song_free(&song);
        checked++;
    }
    free(golden);
    assert(checked > 20);
    printf("  PASS (%d fixtures x 2 rates)\n", checked);
}

/* A deliberately loud song: every channel at full volume, many simultaneous notes. */
static const char *LOUD_SONG =
    "chip gameboy\nbpm 140\n"
    "inst p1 type=pulse1 duty=50 env=gb:15,flat,0\n"
    "inst p2 type=pulse2 duty=25 env=gb:15,flat,0\n"
    "inst w type=wave wave=[15,15,15,15,15,15,15,15,0,0,0,0,0,0,0,0,15,15,15,15,15,15,15,15,0,0,0,0,0,0,0,0] volume=100\n"
    "inst n type=noise gb:width=15 env=gb:15,flat,0\n"
    "pat a = C5 E5 G5 C6 C5 E5 G5 C6\n"
    "pat b = C4 G4 C5 G4 C4 G4 C5 G4\n"
    "pat c = C3 C3 G3 G3 C3 C3 G3 G3\n"
    "pat d = C5 C5 C5 C5 C5 C5 C5 C5\n"
    "seq sa = a a a a\nseq sb = b b b b\nseq sc = c c c c\nseq sd = d d d d\n"
    "channel 1 => inst p1 seq sa\nchannel 2 => inst p2 seq sb\n"
    "channel 3 => inst w seq sc\nchannel 4 => inst n seq sd\n";

static const char *QUIET_SONG =
    "chip gameboy\nbpm 120\n"
    "inst p1 type=pulse1 duty=50 env=gb:3,down,2\n"
    "pat a = C5 . E5 .\nseq sa = a a\nchannel 1 => inst p1 seq sa\n";

static const char *TAIL_SONG = /* vibrato + portamento + bend exercise effect paths */
    "chip gameboy\nbpm 100\n"
    "inst p1 type=pulse1 duty=50 env=gb:15,flat,0\n"
    "inst p2 type=pulse2 duty=75 env=gb:15,flat,0\n"
    "effect v = vib:4,6,sine\n"
    "effect b = bend:+2,linear,0.1,0.2\n"
    "pat a = C5<v>:2 E5<b>:2 G5 C6<v>:2\n"
    "pat c = C5 E5<b>:2 G5<v>:2 C6\n"
    "seq sa = a a\nseq sc = c c\n"
    "channel 1 => inst p1 seq sa\nchannel 2 => inst p2 seq sc\n";

static void test_synthetic(void) {
    printf("synthetic songs...\n");
    const char *songs[] = { LOUD_SONG, QUIET_SONG, TAIL_SONG };
    const char *names[] = { "loud 4-channel full-volume", "quiet single note", "effects (vib/bend)" };
    for (int i = 0; i < 3; i++) {
        bax_song_t song;
        bax_error_t err;
        if (!bax_song_parse(songs[i], strlen(songs[i]), &song, &err)) {
            printf("  parse failed for %s: %s\n", names[i], err.message);
            assert(0);
        }
        check_song(&song, 44118u, names[i]);
        check_song(&song, 44100u, names[i]);
        bax_song_free(&song);
    }
    printf("  PASS\n");
}

/* The streaming pass must not allocate: pool high-water is unchanged across it. */
static void test_no_allocation(void) {
    printf("streaming pass allocates nothing...\n");
    bax_song_t song;
    bax_error_t err;
    assert(bax_song_parse(LOUD_SONG, strlen(LOUD_SONG), &song, &err));
    gb_song_blob_t blob;
    char e[256];
    assert(gb_blob_build(&song, 44118u, &blob, e, sizeof(e)));
    size_t live = bax_mem_live_blocks();
    size_t used = bax_mem_in_use();
    bax_mem_reset_high_water();
    (void)gb_peak_scale_q15(&blob);
    assert(bax_mem_live_blocks() == live);
    assert(bax_mem_in_use() == used);
    assert(bax_mem_high_water() == used); /* no transient allocation either */
    gb_blob_free(&blob);
    bax_song_free(&song);
    printf("  PASS\n");
}

int main(void) {
    test_fixtures();
    test_synthetic();
    test_no_allocation();
    printf("nonzero scales exercised: %d\n", g_nonzero_scales);
    assert(g_nonzero_scales > 0); /* SC-003: a song that actually needs limiting */
    printf("All peak-scale tests passed.\n");
    return 0;
}
