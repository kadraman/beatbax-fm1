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
 * Feature 009: measure what the song engine needs, so the device pool size is
 * a measured constant rather than a guess (FR-012).
 *
 * For each fixture it reports
 *   - heap high-water (payload bytes) during parse, canonical write, and compile,
 *   - the live bytes of the finished model and of the finished blob,
 *   - the smallest pool (bytes, 8-byte block headers included) that completes
 *     parse + write + compile, found by binary search on the real pool backend,
 *   - the deepest stack use (painted-stack high-water mark) of the whole run.
 *
 * These are host (x86-64) numbers. Pointers are 8 bytes here and 4 on the FM-1,
 * so the pool figure is an upper bound for the device; the on-device self-test
 * (firmware/app/engine_selftest.c) reports the real values and is what
 * docs/hardware/checklist-009.md records.
 *
 * Usage: engine-mem <song.bax> ...
 */

#include "bax_rt.h"
#include "gb_embed.h"
#include "gb_expand.h"
#include "song_parse.h"
#include "song_write.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEVICE_RATE 44118u
#define STACK_ARENA (512u * 1024u)
#define PAINT 0xA5

static int g_breakdown; /* feature 010: print a per-type model breakdown */

static char *read_all(const char *path, size_t *len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "engine-mem: cannot open %s\n", path);
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fprintf(stderr, "engine-mem: cannot seek %s\n", path);
        fclose(fp);
        return NULL;
    }
    long sz = ftell(fp);
    if (sz < 0) {
        fprintf(stderr, "engine-mem: cannot size %s\n", path);
        fclose(fp);
        return NULL;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        fprintf(stderr, "engine-mem: cannot rewind %s\n", path);
        fclose(fp);
        return NULL;
    }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fprintf(stderr, "engine-mem: out of memory reading %s\n", path);
        fclose(fp);
        return NULL;
    }
    size_t rd = fread(buf, 1, (size_t)sz, fp);
    if (ferror(fp)) {
        fprintf(stderr, "engine-mem: read error on %s\n", path);
        free(buf);
        fclose(fp);
        return NULL;
    }
    fclose(fp);
    buf[rd] = '\0';
    *len = rd;
    return buf;
}

typedef struct {
    size_t parse_hw, write_hw, compile_hw;
    size_t model_live, blob_live, canon_len;
    uint32_t blob_events, blob_insts, blob_fxs; /* feature 010: blob record counts */
    int ok; /* 1 = completed, 0 = refused by the engine itself (not memory) */
} phases_t;

/* One full pipeline run; fills `ph` when non-NULL. Returns 1 on success. */
static int run_pipeline(const char *text, size_t len, phases_t *ph) {
    bax_song_t song;
    bax_error_t err;
    bax_mem_reset_high_water();
    if (!bax_song_parse(text, len, &song, &err)) return 0;
    size_t model_live = bax_mem_in_use();
    size_t parse_hw = bax_mem_high_water();

    bax_mem_reset_high_water();
    char *canon = NULL;
    size_t canon_len = 0;
    if (!bax_song_write_alloc(&song, &canon, &canon_len)) {
        bax_song_free(&song);
        return 0;
    }
    size_t write_hw = bax_mem_high_water();
    bax_free(canon);

    bax_mem_reset_high_water();
    gb_song_blob_t blob;
    char e[256];
    if (!gb_blob_build(&song, DEVICE_RATE, &blob, e, sizeof(e))) {
        bax_song_free(&song);
        return 0;
    }
    size_t compile_hw = bax_mem_high_water();
    size_t blob_live = bax_mem_in_use() - model_live;
    uint32_t blob_events = blob.event_count;
    uint32_t blob_insts = blob.inst_count;
    uint32_t blob_fxs = blob.fx_count;
    gb_blob_free(&blob);
    bax_song_free(&song);
    if (ph) {
        ph->parse_hw = parse_hw;
        ph->write_hw = write_hw;
        ph->compile_hw = compile_hw;
        ph->model_live = model_live;
        ph->blob_live = blob_live;
        ph->blob_events = blob_events;
        ph->blob_insts = blob_insts;
        ph->blob_fxs = blob_fxs;
        ph->canon_len = canon_len;
        ph->ok = 1;
    }
    return 1;
}

/* ---- per-type model breakdown (feature 010, T002) ---- */

static void report_model(const bax_song_t *song) {
    size_t n_tok = 0, n_step = 0, n_item = 0, n_ref = 0, n_part = 0, n_form_ref = 0;
    size_t rhs_bytes = 0, ref_bytes = 0, sec_bytes = 0, form_bytes = 0;
    size_t i, j, k;

    for (i = 0; i < song->pattern_count; i++) {
        const bax_pattern_t *p = &song->patterns[i];
        n_tok += p->token_count;
        rhs_bytes += p->rhs ? strlen(p->rhs) + 1 : 0;
    }
    for (i = 0; i < song->subpattern_count; i++)
        n_step += song->subpatterns[i].step_count;
    for (i = 0; i < song->sequence_count; i++)
        n_item += song->sequences[i].item_count;
    for (i = 0; i < BAX_MAX_CHANNELS; i++) {
        n_ref += song->channels[i].ref_count;
        for (j = 0; j < song->channels[i].ref_count; j++)
            ref_bytes += song->channels[i].ref_names[j] ? strlen(song->channels[i].ref_names[j]) + 1 : 0;
    }
    for (i = 0; i < song->section_count; i++) {
        const bax_section_t *s = &song->sections[i];
        n_part += s->part_count;
        for (j = 0; j < s->part_count; j++)
            for (k = 0; k < s->parts[j].pattern_count; k++)
                sec_bytes += s->parts[j].patterns[k] ? strlen(s->parts[j].patterns[k]) + 1 : 0;
    }
    for (i = 0; i < song->form_count; i++) {
        const bax_form_t *f = &song->forms[i];
        n_form_ref += f->section_count;
        for (j = 0; j < f->section_count; j++)
            form_bytes += f->section_names[j] ? strlen(f->section_names[j]) + 1 : 0;
    }

    printf("  model breakdown (theoretical sizeof sum; allocator adds 8 B/block):\n");
    printf("    song fixed              %4zu x %4zu = %6zu\n", (size_t)1, sizeof(bax_song_t), sizeof(bax_song_t));
    printf("    instruments             %4zu x %4zu = %6zu\n", song->instrument_count, sizeof(bax_instrument_t), song->instrument_count * sizeof(bax_instrument_t));
    printf("    effects                 %4zu x %4zu = %6zu\n", song->effect_count, sizeof(bax_effect_t), song->effect_count * sizeof(bax_effect_t));
    printf("    patterns                %4zu x %4zu = %6zu\n", song->pattern_count, sizeof(bax_pattern_t), song->pattern_count * sizeof(bax_pattern_t));
    printf("    pattern tokens          %4zu x %4zu = %6zu   <-- dominant\n", n_tok, sizeof(bax_pat_token_t), n_tok * sizeof(bax_pat_token_t));
    printf("    pattern rhs strings                         %6zu\n", rhs_bytes);
    printf("    subpatterns             %4zu x %4zu = %6zu\n", song->subpattern_count, sizeof(bax_subpat_t), song->subpattern_count * sizeof(bax_subpat_t));
    printf("    subpat steps            %4zu x %4zu = %6zu\n", n_step, sizeof(bax_subpat_step_t), n_step * sizeof(bax_subpat_step_t));
    printf("    sequences               %4zu x %4zu = %6zu\n", song->sequence_count, sizeof(bax_sequence_t), song->sequence_count * sizeof(bax_sequence_t));
    printf("    sequence items          %4zu x %4zu = %6zu\n", n_item, sizeof(bax_seq_item_t), n_item * sizeof(bax_seq_item_t));
    printf("    sections                %4zu x %4zu = %6zu\n", song->section_count, sizeof(bax_section_t), song->section_count * sizeof(bax_section_t));
    printf("    section parts           %4zu x %4zu = %6zu\n", n_part, sizeof(bax_section_part_t), n_part * sizeof(bax_section_part_t));
    printf("    section pattern refs                        %6zu\n", sec_bytes);
    printf("    forms                   %4zu x %4zu = %6zu\n", song->form_count, sizeof(bax_form_t), song->form_count * sizeof(bax_form_t));
    printf("    form section refs                           %6zu\n", form_bytes);
    printf("    channels                %4zu x %4zu = %6zu\n", (size_t)BAX_MAX_CHANNELS, sizeof(bax_channel_t), (size_t)BAX_MAX_CHANNELS * sizeof(bax_channel_t));
    printf("    channel ref strings                         %6zu\n", ref_bytes);
    printf("    measured model_live                         %6zu\n", bax_mem_in_use());
}

static const char *g_text;
static size_t g_len;
static int g_run_ok;

static void __attribute__((noinline)) do_run(void) { g_run_ok = run_pipeline(g_text, g_len, NULL); }

/* Paint a large region below the caller, then run the pipeline over it. */
static size_t __attribute__((noinline)) paint_below(uintptr_t *low_out) {
    volatile unsigned char arena[STACK_ARENA];
    for (size_t i = 0; i < sizeof(arena); i++) arena[i] = PAINT;
    *low_out = (uintptr_t)arena; /* address only; the frame is gone once we return */
    return sizeof(arena);
}

static size_t __attribute__((noinline)) measure_stack(void) {
    /* paint_below's frame is released on return; the pipeline's frames then occupy
     * the same addresses, so untouched paint marks how deep the stack went. */
    uintptr_t low = 0;
    size_t n = paint_below(&low);
    volatile unsigned char *base = (volatile unsigned char *)low;
    do_run();
    size_t untouched = 0;
    while (untouched < n && base[untouched] == PAINT) untouched++;
    return n - untouched;
}

/* ---- minimal pool ---- */

static int fits(const char *text, size_t len, size_t bytes, uint64_t *mem) {
    if (!bax_mem_use_pool(mem, bytes & ~(size_t)7)) return 0;
    int ok = run_pipeline(text, len, NULL);
    int clean = (bax_mem_live_blocks() == 0);
    bax_mem_use_libc();
    return ok && clean;
}

static size_t min_pool(const char *text, size_t len) {
    size_t cap = 64u << 20;
    uint64_t *mem = (uint64_t *)malloc(cap);
    size_t lo = 4096, hi = cap;
    if (!fits(text, len, hi, mem)) {
        free(mem);
        return 0;
    }
    while (hi - lo > 64) {
        size_t mid = (lo + hi) / 2;
        if (fits(text, len, mid, mem)) hi = mid;
        else lo = mid;
    }
    free(mem);
    return hi;
}

int main(int argc, char **argv) {
    int first = 1;
    int i;
    while (first < argc && strcmp(argv[first], "--breakdown") == 0) {
        g_breakdown = 1;
        first++;
    }
    if (first >= argc) {
        fprintf(stderr, "usage: engine-mem [--breakdown] <song.bax> ...\n");
        return 2;
    }
    printf("%-46s %9s %9s %9s %9s %9s %9s %9s\n", "fixture", "parse_hw", "write_hw", "comp_hw",
           "model", "blob", "min_pool", "stack");
    size_t m_parse = 0, m_write = 0, m_comp = 0, m_pool = 0, m_stack = 0;
    int rows = 0;
    for (i = first; i < argc; i++) {
        size_t len = 0;
        char *text = read_all(argv[i], &len);
        if (!text) continue;
        phases_t ph;
        memset(&ph, 0, sizeof(ph));
        bax_mem_use_libc();
        if (!run_pipeline(text, len, &ph) || !ph.ok) {
            free(text);
            continue; /* refused for a non-memory reason; nothing to size */
        }
        if (g_breakdown) {
            bax_song_t song;
            bax_error_t err;
            printf("\n%s\n", argv[i]);
            if (bax_song_parse(text, len, &song, &err)) {
                report_model(&song);
                bax_song_free(&song);
            }
            printf("  compile transient: resolved events %u x %zu = %zu\n",
                   ph.blob_events, sizeof(gb_resolved_event_t),
                   (size_t)ph.blob_events * sizeof(gb_resolved_event_t));
            printf("  blob: insts %u x %zu + fxs %u x %zu + events %u x %zu = %zu (measured %zu)\n",
                   ph.blob_insts, sizeof(gb_song_inst_t), ph.blob_fxs, sizeof(gb_song_fx_t),
                   ph.blob_events, sizeof(gb_song_event_t),
                   (size_t)ph.blob_insts * sizeof(gb_song_inst_t) +
                       (size_t)ph.blob_fxs * sizeof(gb_song_fx_t) +
                       (size_t)ph.blob_events * sizeof(gb_song_event_t),
                   ph.blob_live);
        }
        size_t pool = min_pool(text, len);
        g_text = text;
        g_len = len;
        size_t stack = measure_stack();
        printf("%-46s %9zu %9zu %9zu %9zu %9zu %9zu %9zu\n", argv[i], ph.parse_hw, ph.write_hw,
               ph.compile_hw, ph.model_live, ph.blob_live, pool, stack);
        if (ph.parse_hw > m_parse) m_parse = ph.parse_hw;
        if (ph.write_hw > m_write) m_write = ph.write_hw;
        if (ph.compile_hw > m_comp) m_comp = ph.compile_hw;
        if (pool > m_pool) m_pool = pool;
        if (stack > m_stack) m_stack = stack;
        rows++;
        free(text);
    }
    printf("\n%d fixtures measured. Maxima (host x86-64):\n", rows);
    printf("  parse high-water   %zu bytes\n", m_parse);
    printf("  write high-water   %zu bytes\n", m_write);
    printf("  compile high-water %zu bytes\n", m_comp);
    printf("  minimum pool       %zu bytes (8-byte headers included)\n", m_pool);
    printf("  stack depth        %zu bytes\n", m_stack);
    return 0;
}
