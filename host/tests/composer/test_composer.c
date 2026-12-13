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
 * Feature 005 composer core tests (decision D6): step math, navigation, the
 * control table, every model edit operation with canonical round-trips, the
 * controller driven by raw input events, and edits applied to every fixture.
 *
 *   test_composer [--out DIR] [fixture.bax ...]
 *
 * With --out the binary also writes the songs it built to DIR so
 * tools/test-composer.py can verify them with the BeatBax CLI oracle.
 */

#include "bax_rt.h"
#include "composer.h"
#include "controls.h"
#include "edit.h"
#include "gb_embed.h"
#include "glyphs.h"
#include "grid.h"
#include "nav.h"
#include "screens.h"
#include "solo.h"
#include "song_parse.h"
#include "song_write.h"
#include "steps.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fail;
static int g_checks;
static const char *g_out_dir;

#define CHECK(cond) \
    do { \
        g_checks++; \
        if (!(cond)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_fail++; \
        } \
    } while (0)

#define CHECK_ST(expr, want) \
    do { \
        edit_status_t st_ = (expr); \
        g_checks++; \
        if (st_ != (want)) { \
            printf("FAIL %s:%d: %s = %d (%s), want %d\n", __FILE__, __LINE__, #expr, (int)st_, \
                   edit_status_text(st_), (int)(want)); \
            g_fail++; \
        } \
    } while (0)

/* ------------------------------------------------------------------------ */
/* Helpers                                                                   */
/* ------------------------------------------------------------------------ */

/* Control-table context (feature 013): the focused voice and the Song shape.
 * One static scratch per call keeps `ctl_*(page, ..., ctx_for(...))` terse in
 * the table checks below; never use it twice in one expression. */
static const ctl_ctx_t *ctx_for(int voice, int structured) {
    static ctl_ctx_t ctx;
    ctx.voice = voice;
    ctx.structured = structured;
    return &ctx;
}

static char *write_text(const bax_song_t *song) {
    char *out = NULL;
    size_t len = 0;
    if (!bax_song_write_alloc(song, &out, &len)) return NULL;
    return out;
}

/* write -> parse -> write must be byte-identical. */
static int idempotent(const bax_song_t *song, const char *what) {
    char *a = write_text(song);
    if (!a) {
        printf("FAIL idempotent(%s): write failed\n", what);
        g_fail++;
        return 0;
    }
    bax_song_t re;
    bax_error_t err;
    int ok = 0;
    if (!bax_song_parse(a, strlen(a), &re, &err)) {
        printf("FAIL idempotent(%s): re-parse failed: %s\n--- text ---\n%s", what, err.message, a);
        g_fail++;
    } else {
        char *b = write_text(&re);
        if (!b || strcmp(a, b) != 0) {
            printf("FAIL idempotent(%s): second write differs\n--- first ---\n%s--- second ---\n%s", what, a,
                   b ? b : "(null)");
            g_fail++;
        } else {
            ok = 1;
        }
        bax_free(b);
        bax_song_free(&re);
    }
    g_checks++;
    bax_free(a);
    return ok;
}

static int contains(const char *text, const char *needle) {
    return text && strstr(text, needle) != NULL;
}

static int song_contains(const bax_song_t *song, const char *needle) {
    char *t = write_text(song);
    int r = contains(t, needle);
    if (!r) printf("  (missing \"%s\" in:\n%s)\n", needle, t ? t : "(null)");
    bax_free(t);
    return r;
}

static int song_lacks(const bax_song_t *song, const char *needle) {
    char *t = write_text(song);
    int r = !contains(t, needle);
    if (!r) printf("  (unexpected \"%s\" in:\n%s)\n", needle, t ? t : "(null)");
    bax_free(t);
    return r;
}

static void dump_song(const bax_song_t *song, const char *name) {
    if (!g_out_dir) return;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.bax", g_out_dir, name);
    char *t = write_text(song);
    FILE *fp = fopen(path, "wb");
    if (fp && t) {
        fwrite(t, 1, strlen(t), fp);
    } else {
        printf("FAIL: cannot write %s (%s)\n", path, fp ? "writer failed" : "cannot open file");
        g_fail++;
    }
    if (fp) fclose(fp);
    bax_free(t);
}

static int parse_text(const char *text, bax_song_t *song) {
    bax_error_t err;
    if (!bax_song_parse(text, strlen(text), song, &err)) {
        printf("FAIL: parse failed: %s\n", err.message);
        g_fail++;
        return 0;
    }
    return 1;
}

static const bax_pat_token_t *tok(const bax_song_t *s, size_t pat, size_t i) {
    return &s->patterns[pat].tokens[i];
}

static size_t total_steps(const bax_song_t *s, size_t pat) {
    return steps_pattern_length(&s->patterns[pat]);
}

/* ------------------------------------------------------------------------ */
/* Steps                                                                     */
/* ------------------------------------------------------------------------ */

static void test_steps(void) {
    char name[8];
    steps_midi_name(60, name);
    CHECK(strcmp(name, "C4") == 0);
    steps_midi_name(61, name);
    CHECK(strcmp(name, "C#4") == 0);
    steps_midi_name(53, name);
    CHECK(strcmp(name, "F3") == 0);
    steps_midi_name(119, name);
    CHECK(strcmp(name, "B8") == 0);
    steps_midi_name(12, name);
    CHECK(strcmp(name, "C0") == 0);
    steps_midi_name(5, name); /* clamps */
    CHECK(strcmp(name, "C0") == 0);

    int midi = 0;
    CHECK(steps_parse_note("C4", &midi) && midi == 60);
    CHECK(steps_parse_note("Eb5", &midi) && midi == 75);
    CHECK(steps_parse_note("B#3", &midi) && midi == 60);
    CHECK(steps_parse_note("A#7", &midi) && midi == 106);
    CHECK(!steps_parse_note("H4", &midi));
    CHECK(!steps_parse_note("C", &midi));
    CHECK(!steps_parse_note("C4x", &midi));
    CHECK(!steps_parse_note("C4*2", &midi));
    CHECK(!steps_parse_note("", &midi));
    CHECK(steps_midi_from(0, 4) == 60 && steps_midi_from(-1, 4) == -1);

    CHECK(steps_key_midi(0, 0) == 53);
    CHECK(steps_key_midi(26, 0) == 79);
    CHECK(steps_key_midi(0, 1) == 65);
    CHECK(steps_key_midi(0, -3) == 17);
    CHECK(steps_key_midi(26, 9) == STEPS_MIDI_MAX);

    CHECK(steps_page_count(0) == 1 && steps_page_count(16) == 1 && steps_page_count(17) == 2);
    CHECK(steps_page_of(15) == 0 && steps_page_of(16) == 1 && steps_page_first(2) == 32);

    bax_song_t s;
    CHECK(parse_text("chip gameboy\nbpm 120\npat p = C4:3 . - inst bass E4 vol:7 hat .\n", &s));
    const bax_pattern_t *pat = &s.patterns[0];
    CHECK(steps_pattern_length(pat) == 8);
    step_cell_t cells[16];
    memset(cells, 0xAA, sizeof(cells));
    CHECK(steps_layout(pat, cells, 16) == 8);
    CHECK(cells[0].kind == STEP_NOTE && cells[0].midi == 60 && cells[0].span == 3);
    CHECK(cells[1].kind == STEP_CONT && cells[2].kind == STEP_CONT && cells[2].midi == 60);
    CHECK(cells[3].kind == STEP_REST && cells[4].kind == STEP_HOLD);
    CHECK(cells[5].kind == STEP_NOTE && cells[5].midi == 64 && (cells[5].flags & STEP_F_INST));
    CHECK(cells[6].kind == STEP_HIT && (cells[6].flags & STEP_F_VOL));
    CHECK(cells[7].kind == STEP_REST && cells[7].flags == 0);
    /* Range fetch: page-style window starting inside the pattern. */
    step_cell_t win[4];
    CHECK(steps_layout_range(pat, 4, win, 4) == 8);
    CHECK(win[0].kind == STEP_HOLD && win[1].kind == STEP_NOTE);
    bax_song_free(&s);
}

/* ------------------------------------------------------------------------ */
/* Navigation                                                                */
/* ------------------------------------------------------------------------ */

static void test_nav(void) {
    nav_t n;
    nav_init(&n);
    CHECK(nav_page(&n) == PG_SONG);
    static const page_t order[5] = { PG_SEQUENCE, PG_PATTERN, PG_INSTRUMENT, PG_MIX, PG_SONG };
    for (int i = 0; i < 5; i++) {
        nav_seq(&n);
        CHECK(nav_page(&n) == order[i]);
    }
    /* Detail pages stack on a screen; HOME backs out one level at a time. */
    nav_goto(&n, SCREEN_INSTRUMENT);
    nav_open(&n, PG_ENV);
    CHECK(nav_page(&n) == PG_ENV);
    nav_open(&n, PG_PATTERN); /* a main page is not a detail page: ignored */
    CHECK(nav_page(&n) == PG_ENV);
    CHECK(nav_back(&n) == NAV_RESULT_BACKED && nav_page(&n) == PG_INSTRUMENT);
    CHECK(nav_back(&n) == NAV_RESULT_BACKED && nav_page(&n) == PG_SONG);
    CHECK(nav_back(&n) == NAV_RESULT_AT_HOME && nav_page(&n) == PG_SONG);
    /* SEQ closes a detail page. */
    nav_goto(&n, SCREEN_PATTERN);
    nav_open(&n, PG_FX);
    nav_seq(&n);
    CHECK(nav_page(&n) == PG_INSTRUMENT);

    /* HOME: short press backs out, long hold shows help and does not. */
    nav_goto(&n, SCREEN_MIX);
    nav_home_press(&n, 1000);
    CHECK(nav_tick(&n, 1599) == 0 && !n.help);
    CHECK(nav_home_release(&n, 1600) == NAV_RESULT_BACKED && nav_page(&n) == PG_SONG);

    nav_goto(&n, SCREEN_MIX);
    nav_home_press(&n, 5000);
    CHECK(nav_tick(&n, 5599) == 0);
    CHECK(nav_tick(&n, 5600) == 1 && n.help);
    CHECK(nav_tick(&n, 5700) == 0); /* only one appearance */
    CHECK(nav_home_release(&n, 6000) == NAV_RESULT_HELP_END && !n.help);
    CHECK(nav_page(&n) == PG_MIX); /* did not back out */
    CHECK(nav_home_release(&n, 6100) == NAV_RESULT_NONE);
    /* The tick counter survives wraparound of the millisecond clock. */
    nav_home_press(&n, 0xFFFFFF00u);
    CHECK(nav_tick(&n, 0x00000300u) == 1);
    nav_home_release(&n, 0x400);
}

/* ------------------------------------------------------------------------ */
/* Controls                                                                  */
/* ------------------------------------------------------------------------ */

static void test_controls(void) {
    /* D2: the full 14-button raw-id table (T034). */
    CHECK(ctl_button_from_raw(0) == BTN_OCT_DOWN);
    CHECK(ctl_button_from_raw(1) == BTN_OCT_UP);
    CHECK(ctl_button_from_raw(2) == BTN_FX);
    CHECK(ctl_button_from_raw(3) == BTN_SELECT);
    CHECK(ctl_button_from_raw(4) == BTN_ENV);
    CHECK(ctl_button_from_raw(5) == BTN_LFO);
    CHECK(ctl_button_from_raw(6) == BTN_EDIT);
    CHECK(ctl_button_from_raw(7) == BTN_GLO);
    CHECK(ctl_button_from_raw(8) == BTN_HOME);
    CHECK(ctl_button_from_raw(9) == BTN_SAVE);
    CHECK(ctl_button_from_raw(10) == BTN_ARP);
    CHECK(ctl_button_from_raw(11) == BTN_SEQ);
    CHECK(ctl_button_from_raw(12) == BTN_PLAY);
    CHECK(ctl_button_from_raw(13) == BTN_REC);
    int mapped = 0;
    for (int i = 0; i < CTL_RAW_BUTTONS; i++) {
        if (ctl_button_from_raw(i) != BTN_NONE) mapped++;
    }
    CHECK(mapped == CTL_RAW_BUTTONS);
    CHECK(ctl_button_from_raw(-1) == BTN_NONE && ctl_button_from_raw(CTL_RAW_BUTTONS) == BTN_NONE);

    /* Help card enumerates every control exactly once. */
    int seen[BTN_COUNT + ENC_COUNT + 2];
    memset(seen, 0, sizeof(seen));
    for (int i = 0; i < CTL_HELP_LINES; i++) {
        ctl_control_t c = ctl_help_control(i);
        int slot;
        if (c.kind == CTL_BUTTON) slot = c.index;
        else if (c.kind == CTL_ENCODER) slot = BTN_COUNT + c.index;
        else if (c.kind == CTL_NOTE_KEY) slot = BTN_COUNT + ENC_COUNT;
        else slot = BTN_COUNT + ENC_COUNT + 1;
        CHECK(slot < (int)(sizeof(seen) / sizeof(seen[0])));
        seen[slot]++;
        CHECK(ctl_control_name(c)[0] != '\0' && strcmp(ctl_control_name(c), "?") != 0);
    }
    CHECK(CTL_HELP_LINES == BTN_COUNT + ENC_COUNT + 2);
    for (size_t i = 0; i < sizeof(seen) / sizeof(seen[0]); i++) CHECK(seen[i] == 1);

    /* FR-004: every page x control has a job or an explicit unused response.
       The Song page is checked in its builder shape, where PAGE/CURSOR work, and
       the Sequence page in both shapes (feature 015: its classic map advertises
       OCTAVE / BIND SEQ, which a section part cannot carry). */
    int unused_total = 0;
    for (int p = 0; p < PG_COUNT; p++) {
        int shapes = (p == PG_SONG || p == PG_SEQUENCE) ? 2 : 1;
        for (int structured = 0; structured < shapes; structured++) {
            for (int i = 0; i < CTL_HELP_LINES; i++) {
                ctl_control_t c = ctl_help_control(i);
                ctl_job_t j = ctl_job((page_t)p, c, ctx_for(BAX_VOICE_PULSE1, structured));
                CHECK(j.label != NULL && j.label[0] != '\0');
                if (j.unused) {
                    unused_total++;
                    char buf[64];
                    ctl_unused_text((page_t)p, c, ctx_for(BAX_VOICE_PULSE1, structured), buf, sizeof(buf));
                    CHECK(strlen(buf) > 6 && strstr(buf, ctl_control_name(c)) == buf);
                }
            }
            /* FR-003: K1-K4 are four labeled parameters on every page, for every voice. */
            for (int k = 0; k < 4; k++) {
                for (int v = 0; v <= BAX_VOICE_NOISE; v++) {
                    const char *l = ctl_knob_label((page_t)p, k, ctx_for(v, structured));
                    CHECK(l[0] != '\0' && l[0] != '@' && strcmp(l, "?") != 0);
                }
                ctl_control_t kc = { CTL_ENCODER, (uint8_t)k };
                /* A knob may be explicitly unused ("UNUSED HERE" is what the panel
                   shows for it); everything else must have a job. */
                ctl_job_t kj = ctl_job((page_t)p, kc, ctx_for(BAX_VOICE_PULSE1, structured));
                CHECK(kj.label[0] != '\0' && kj.label[0] != '@');
                if (kj.unused) {
                    CHECK(strcmp(ctl_knob_label((page_t)p, k, ctx_for(BAX_VOICE_PULSE1, structured)),
                                 "UNUSED HERE") == 0);
                }
            }
            /* Controls that always work. */
            static const ctl_button_t always[] = { BTN_SEQ, BTN_HOME, BTN_ENV, BTN_LFO, BTN_FX,
                                                   BTN_ARP, BTN_GLO, BTN_OCT_DOWN, BTN_OCT_UP,
                                                   BTN_PLAY, BTN_REC, BTN_SAVE };
            for (size_t a = 0; a < sizeof(always) / sizeof(always[0]); a++) {
                ctl_control_t bc = { CTL_BUTTON, (uint8_t)always[a] };
                CHECK(!ctl_job((page_t)p, bc, ctx_for(BAX_VOICE_PULSE1, structured)).unused);
            }
            ctl_control_t keys = { CTL_NOTE_KEY, 0 };
            ctl_control_t master = { CTL_MASTER, 0 };
            CHECK(!ctl_job((page_t)p, keys, ctx_for(BAX_VOICE_PULSE1, structured)).unused &&
                  !ctl_job((page_t)p, master, ctx_for(BAX_VOICE_PULSE1, structured)).unused);
        }
    }
    CHECK(unused_total > 0);

    /* Feature 013: the Song page has two maps and the movement encoders work on
       the builder one; PAGE is unused only on the classic shape. */
    {
        ctl_control_t cursor = { CTL_ENCODER, ENC_CURSOR };
        ctl_control_t page = { CTL_ENCODER, ENC_PAGE };
        ctl_control_t select = { CTL_BUTTON, BTN_SELECT };
        ctl_control_t edit = { CTL_BUTTON, BTN_EDIT };
        CHECK(!ctl_job(PG_SONG, cursor, ctx_for(BAX_VOICE_PULSE1, 1)).unused);
        CHECK(!ctl_job(PG_SONG, page, ctx_for(BAX_VOICE_PULSE1, 1)).unused);
        CHECK(ctl_job(PG_SONG, page, ctx_for(BAX_VOICE_PULSE1, 0)).unused);
        CHECK(strcmp(ctl_job(PG_SONG, cursor, ctx_for(BAX_VOICE_PULSE1, 1)).label, "SECTION") == 0);
        CHECK(strcmp(ctl_job(PG_SONG, page, ctx_for(BAX_VOICE_PULSE1, 1)).label, "ROLE") == 0);
        CHECK(strcmp(ctl_job(PG_SONG, select, ctx_for(BAX_VOICE_PULSE1, 1)).label,
                     "OPEN PATTERN / ADD (+)") == 0);
        CHECK(strcmp(ctl_job(PG_SONG, select, ctx_for(BAX_VOICE_PULSE1, 0)).label, "MAKE SECTIONAL") == 0);
        CHECK(strcmp(ctl_job(PG_SONG, edit, ctx_for(BAX_VOICE_PULSE1, 1)).label,
                     "PATTERN (+K1) / RENAME (+CURSOR)") == 0);
        CHECK(ctl_job(PG_SONG, edit, ctx_for(BAX_VOICE_PULSE1, 0)).unused);
        CHECK(strcmp(ctl_knob_label(PG_SONG, 0, ctx_for(BAX_VOICE_PULSE1, 1)), "PATTERN") == 0);
        CHECK(strcmp(ctl_knob_label(PG_SONG, 1, ctx_for(BAX_VOICE_PULSE1, 1)), "INSTRUMENT") == 0);
        CHECK(strcmp(ctl_knob_label(PG_SONG, 2, ctx_for(BAX_VOICE_PULSE1, 1)), "TEMPO") == 0);
        CHECK(strcmp(ctl_knob_label(PG_SONG, 3, ctx_for(BAX_VOICE_PULSE1, 1)), "FORM") == 0);
        CHECK(strcmp(ctl_knob_label(PG_SONG, 0, ctx_for(BAX_VOICE_PULSE1, 0)), "TEMPO") == 0);
        CHECK(strcmp(ctl_knob_label(PG_SONG, 2, ctx_for(BAX_VOICE_PULSE1, 0)), "CHANNEL") == 0);
    }

    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 0, ctx_for(BAX_VOICE_PULSE1, 0)), "DUTY") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 0, ctx_for(BAX_VOICE_WAVE, 0)), "SAMPLE") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 0, ctx_for(BAX_VOICE_NOISE, 0)), "WIDTH") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 1, ctx_for(BAX_VOICE_PULSE1, 0)), "LEVEL") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 1, ctx_for(BAX_VOICE_NOISE, 0)), "LEVEL") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 1, ctx_for(BAX_VOICE_WAVE, 0)), "WAVE VOL") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 2, ctx_for(BAX_VOICE_PULSE1, 0)), "PERIOD") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 2, ctx_for(BAX_VOICE_NOISE, 0)), "PERIOD") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 2, ctx_for(BAX_VOICE_WAVE, 0)), "PRESET") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 3, ctx_for(BAX_VOICE_PULSE1, 0)), "UNUSED HERE") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 3, ctx_for(BAX_VOICE_PULSE2, 0)), "UNUSED HERE") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 3, ctx_for(BAX_VOICE_NOISE, 0)), "LENGTH") == 0);
    CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 3, ctx_for(BAX_VOICE_WAVE, 0)), "UNUSED HERE") == 0);
    CHECK(strcmp(ctl_knob_label(PG_ENV, 0, ctx_for(BAX_VOICE_WAVE, 0)), "SAMPLE") == 0);
    CHECK(strcmp(ctl_knob_label(PG_ENV, 0, ctx_for(BAX_VOICE_PULSE2, 0)), "LEVEL") == 0);
    CHECK(strcmp(ctl_knob_label(PG_ENV, 2, ctx_for(BAX_VOICE_NOISE, 0)), "PERIOD") == 0);

    /* Feature 016: ENV on Pulse 1 has an ENVELOPE and a SWEEP view; the
       Instrument page is the same list for every voice. */
    {
        ctl_control_t cur = { CTL_ENCODER, ENC_CURSOR };
        ctl_control_t pg = { CTL_ENCODER, ENC_PAGE };
        ctl_control_t sel = { CTL_BUTTON, BTN_SELECT };
        ctl_control_t edit = { CTL_BUTTON, BTN_EDIT };
        ctl_ctx_t p1 = { BAX_VOICE_PULSE1, 0, 0 };
        ctl_ctx_t p1s = { BAX_VOICE_PULSE1, 0, 1 };
        ctl_ctx_t wv = { BAX_VOICE_WAVE, 0, 0 };
        ctl_ctx_t p2 = { BAX_VOICE_PULSE2, 0, 0 };
        CHECK(strcmp(ctl_job(PG_ENV, pg, &wv).label, "PAGE OF 16 SAMPLES") == 0);
        CHECK(strcmp(ctl_job(PG_ENV, cur, &wv).label, "WAVE SAMPLE") == 0);
        CHECK(ctl_job(PG_ENV, pg, &p1).unused);
        CHECK(ctl_job(PG_ENV, cur, &p1).unused);
        CHECK(strcmp(ctl_job(PG_ENV, sel, &p1).label, "SWEEP") == 0);
        CHECK(strcmp(ctl_job(PG_ENV, sel, &p1s).label, "ENVELOPE") == 0);
        CHECK(strcmp(ctl_job(PG_ENV, sel, &wv).label, "WAVE LIST") == 0);
        CHECK(strcmp(ctl_job(PG_ENV, sel, &p2).label, "DONE (BACK)") == 0);
        CHECK(strcmp(ctl_knob_label(PG_ENV, 0, &p1s), "TIME") == 0);
        CHECK(strcmp(ctl_knob_label(PG_ENV, 1, &p1s), "MODE") == 0);
        CHECK(strcmp(ctl_knob_label(PG_ENV, 2, &p1s), "SHIFT") == 0);
        CHECK(strcmp(ctl_job(PG_INSTRUMENT, pg, &p1).label, "PAGE OF 8 INSTRUMENTS") == 0);
        CHECK(strcmp(ctl_job(PG_INSTRUMENT, pg, &wv).label, "PAGE OF 8 INSTRUMENTS") == 0);
        CHECK(strcmp(ctl_job(PG_INSTRUMENT, cur, &wv).label, "INSTRUMENT") == 0);
        CHECK(strcmp(ctl_job(PG_INSTRUMENT, edit, &p1).label,
                     "NEW (+SEL) RENAME (+K3) DELETE (+K4)") == 0);
        CHECK(strcmp(ctl_job(PG_INSTRUMENT, edit, &wv).label,
                     "NEW (+SEL) RENAME (+K3) DELETE (+K4)") == 0);
        CHECK(ctl_job(PG_INSTRUMENT, (ctl_control_t){ CTL_ENCODER, ENC_K4 }, &p1).unused);
        CHECK(ctl_job(PG_INSTRUMENT, (ctl_control_t){ CTL_ENCODER, ENC_K4 }, &p2).unused);
    }
}

/* ------------------------------------------------------------------------ */
/* Edit: song, instruments, effects                                          */
/* ------------------------------------------------------------------------ */

static void test_edit_song(void) {
    bax_song_t s;
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    CHECK(s.instrument_count == 4 && s.pattern_count == 4 && s.sequence_count == 4);
    for (size_t i = 0; i < 4; i++) CHECK(total_steps(&s, i) == EDIT_PAT_DEFAULT_STEPS);
    CHECK(song_contains(&s, "channel 1 => inst lead seq s1"));
    CHECK(song_contains(&s, "channel 3 => inst bass seq s3"));
    CHECK(idempotent(&s, "new song"));
    dump_song(&s, "new_song");

    CHECK_ST(edit_set_bpm(&s, 29), EDIT_RANGE);
    CHECK_ST(edit_set_bpm(&s, 301), EDIT_RANGE);
    CHECK(s.bpm == 120);
    CHECK_ST(edit_set_bpm(&s, 30), EDIT_OK);
    CHECK_ST(edit_adjust_bpm(&s, -100), EDIT_OK);
    CHECK(s.bpm == EDIT_BPM_MIN);
    CHECK_ST(edit_adjust_bpm(&s, 1000), EDIT_OK);
    CHECK(s.bpm == EDIT_BPM_MAX);
    CHECK_ST(edit_set_steps_per_bar(&s, 0), EDIT_RANGE);
    CHECK_ST(edit_set_steps_per_bar(&s, 65), EDIT_RANGE);
    CHECK_ST(edit_set_steps_per_bar(&s, 12), EDIT_OK);
    CHECK_ST(edit_adjust_steps_per_bar(&s, 100), EDIT_OK);
    CHECK(s.steps_per_bar == EDIT_SPB_MAX);
    CHECK_ST(edit_set_steps_per_bar(&s, 8), EDIT_OK);
    CHECK_ST(edit_set_bpm(&s, 144), EDIT_OK);
    CHECK(song_contains(&s, "bpm 144") && song_contains(&s, "stepsPerBar 8"));

    int r, m;
    CHECK_ST(edit_scale_get(&s, &r, &m), EDIT_OK);
    CHECK(r == -1);
    CHECK_ST(edit_scale_set(&s, 2, 2), EDIT_OK);
    CHECK(song_contains(&s, "scale D dorian"));
    CHECK_ST(edit_scale_get(&s, &r, &m), EDIT_OK);
    CHECK(r == 2 && m == 2);
    CHECK_ST(edit_scale_adjust_root(&s, 1), EDIT_OK);
    CHECK_ST(edit_scale_adjust_mode(&s, -10), EDIT_OK);
    CHECK(song_contains(&s, "scale D# major"));
    CHECK_ST(edit_scale_adjust_root(&s, 100), EDIT_OK);
    CHECK(song_contains(&s, "scale B major"));
    CHECK_ST(edit_scale_set(&s, 0, 99), EDIT_RANGE);
    CHECK_ST(edit_scale_set(&s, 12, 0), EDIT_RANGE);
    CHECK(idempotent(&s, "scale edits"));
    CHECK_ST(edit_scale_set(&s, -1, 0), EDIT_OK);
    CHECK(song_lacks(&s, "scale "));
    CHECK_ST(edit_set_bpm(&s, EDIT_BPM_MIN), EDIT_OK);
    CHECK_ST(edit_set_steps_per_bar(&s, EDIT_SPB_MIN), EDIT_OK);
    dump_song(&s, "tempo_min");
    CHECK_ST(edit_set_bpm(&s, EDIT_BPM_MAX), EDIT_OK);
    CHECK_ST(edit_set_steps_per_bar(&s, EDIT_SPB_MAX), EDIT_OK);
    dump_song(&s, "tempo_max");
    CHECK(idempotent(&s, "tempo extremes"));
    bax_song_free(&s);

    /* A scale this page does not know is refused, never rewritten. */
    CHECK(parse_text("chip gameboy\nbpm 120\nscale Db major warn\n", &s));
    char *before = write_text(&s);
    CHECK_ST(edit_scale_get(&s, &r, &m), EDIT_SCALE_UNKNOWN);
    CHECK_ST(edit_scale_adjust_root(&s, 1), EDIT_SCALE_UNKNOWN);
    CHECK_ST(edit_scale_adjust_mode(&s, 1), EDIT_SCALE_UNKNOWN);
    char *after = write_text(&s);
    CHECK(strcmp(before, after) == 0);
    bax_free(before);
    bax_free(after);
    bax_song_free(&s);

    /* Every scale root x mode the page can write is a song the oracle accepts
     * (tools/test-composer.py verifies these files). */
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    for (int mi = 0; mi < EDIT_SCALE_MODES; mi++) {
        for (int ri = 0; ri < EDIT_SCALE_ROOTS; ri++) {
            CHECK_ST(edit_scale_set(&s, ri, mi), EDIT_OK);
            if (ri == 0 || ri == 1 || ri == 11) {
                char fname[64];
                snprintf(fname, sizeof(fname), "scale_%d_%d", ri, mi);
                dump_song(&s, fname);
            }
        }
    }
    bax_song_free(&s);
}

static void test_edit_instruments(void) {
    bax_song_t s;
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    /* lead = 0 (pulse1), harmony = 1 (pulse2), bass = 2 (wave), hat = 3 (noise) */

    CHECK(edit_inst_get(&s, 0, IP_DUTY, 0) == 50000);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_DUTY, 0, 1), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_DUTY, 0) == 75000);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_DUTY, 0, 5), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_DUTY, 0) == 75000);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_DUTY, 0, -9), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_DUTY, 0) == 12500);
    CHECK(song_contains(&s, "duty=12.5"));
    CHECK_ST(edit_inst_adjust(&s, 2, IP_DUTY, 0, 1), EDIT_WRONG_VOICE);
    CHECK(edit_inst_get(&s, 2, IP_DUTY, 0) == EDIT_NA);

    CHECK(edit_inst_get(&s, 0, IP_VOL, 0) == -1);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_VOL, 0, -1), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_VOL, 0) == 14);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_VOL, 0, 99), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_VOL, 0) == EDIT_VOL_MAX);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_VOL, 0, -99), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_VOL, 0) == 0);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_VOL, 0, 10), EDIT_OK);
    CHECK(song_contains(&s, "vol=10"));

    CHECK_ST(edit_inst_adjust(&s, 1, IP_LENGTH, 0, 1), EDIT_OK);
    CHECK(edit_inst_get(&s, 1, IP_LENGTH, 0) == 0);
    CHECK_ST(edit_inst_adjust(&s, 1, IP_LENGTH, 0, 500), EDIT_OK);
    CHECK(edit_inst_get(&s, 1, IP_LENGTH, 0) == EDIT_LENGTH_MAX);
    CHECK_ST(edit_inst_adjust(&s, 1, IP_LENGTH, 0, -500), EDIT_OK);
    CHECK(edit_inst_get(&s, 1, IP_LENGTH, 0) == -1);
    CHECK_ST(edit_inst_adjust(&s, 1, IP_LENGTH, 0, 20), EDIT_OK);

    /* Envelope: pulse and noise; not wave. */
    CHECK_ST(edit_inst_adjust(&s, 0, IP_ENV_LEVEL, 0, -4), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_ENV_LEVEL, 0) == 8);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_ENV_DIR, 0, 1), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_ENV_DIR, 0) == (int)BAX_ENV_DIR_UP);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_ENV_DIR, 0, 9), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_ENV_DIR, 0) == (int)BAX_ENV_DIR_FLAT);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_ENV_PERIOD, 0, 99), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_ENV_PERIOD, 0) == 7);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_ENV_LEVEL, 0, 99), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_ENV_LEVEL, 0) == 15);
    CHECK(song_contains(&s, "env=gb:15,flat,7"));
    CHECK_ST(edit_inst_adjust(&s, 3, IP_ENV_LEVEL, 0, -2), EDIT_OK);
    CHECK_ST(edit_inst_adjust(&s, 2, IP_ENV_LEVEL, 0, 1), EDIT_WRONG_VOICE);

    /* Wave: volume list, samples, presets. */
    CHECK(edit_inst_get(&s, 2, IP_WAVE_VOL, 0) == 100);
    CHECK_ST(edit_inst_adjust(&s, 2, IP_WAVE_VOL, 0, -1), EDIT_OK);
    CHECK(edit_inst_get(&s, 2, IP_WAVE_VOL, 0) == 50);
    CHECK_ST(edit_inst_adjust(&s, 2, IP_WAVE_VOL, 0, -9), EDIT_OK);
    CHECK(edit_inst_get(&s, 2, IP_WAVE_VOL, 0) == 0);
    CHECK_ST(edit_inst_adjust(&s, 2, IP_WAVE_VOL, 0, 2), EDIT_OK);
    CHECK(edit_inst_get(&s, 2, IP_WAVE_VOL, 0) == 50);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_WAVE_VOL, 0, 1), EDIT_WRONG_VOICE);
    CHECK(edit_inst_get(&s, 2, IP_WAVE_SAMPLE, 3) ==
          (int)edit_wave_preset_sample(EDIT_WAVE_DEFAULT, 3)); /* default TRIANGLE */
    CHECK_ST(edit_inst_adjust(&s, 2, IP_WAVE_SAMPLE, 3, 100), EDIT_OK);
    CHECK(edit_inst_get(&s, 2, IP_WAVE_SAMPLE, 3) == 15);
    CHECK_ST(edit_inst_adjust(&s, 2, IP_WAVE_SAMPLE, 3, -100), EDIT_OK);
    CHECK(edit_inst_get(&s, 2, IP_WAVE_SAMPLE, 3) == 0);
    CHECK_ST(edit_inst_adjust(&s, 2, IP_WAVE_SAMPLE, 32, 1), EDIT_RANGE);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_WAVE_SAMPLE, 0, 1), EDIT_WRONG_VOICE);
    for (int p = 0; p < EDIT_WAVE_PRESETS; p++) {
        CHECK_ST(edit_inst_wave_preset(&s, 2, p), EDIT_OK);
        CHECK(s.instruments[2].wave.count == 32);
        for (int i = 0; i < 32; i++) CHECK(s.instruments[2].wave.samples[i] <= 15);
        CHECK(idempotent(&s, "wave preset"));
    }
    CHECK(s.instruments[2].wave.samples[15] ==
          (int)edit_wave_preset_sample(EDIT_WAVE_PRESETS - 1, 15)); /* last preset: METAL */
    CHECK_ST(edit_inst_wave_preset(&s, 2, EDIT_WAVE_PRESETS), EDIT_RANGE);
    CHECK_ST(edit_inst_wave_preset(&s, 0, 0), EDIT_WRONG_VOICE);

    /* Pulse 1 sweep: atomically settable, serialized, refused on other voices. */
    CHECK_ST(edit_inst_set_sweep(&s, 0, 1, 2, BAX_SWEEP_DIR_DOWN, 3), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_SWEEP_PRESENT, 0) == 1);
    CHECK(edit_inst_get(&s, 0, IP_SWEEP_TIME, 0) == 2);
    CHECK(edit_inst_get(&s, 0, IP_SWEEP_DIR, 0) == (int)BAX_SWEEP_DIR_DOWN);
    CHECK(edit_inst_get(&s, 0, IP_SWEEP_SHIFT, 0) == 3);
    CHECK(song_contains(&s, "sweep={\"time\":2,\"direction\":\"down\",\"shift\":3}"));
    CHECK(idempotent(&s, "sweep"));
    CHECK_ST(edit_inst_set_sweep(&s, 1, 1, 0, 0, 0), EDIT_WRONG_VOICE);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_SWEEP_TIME, 0, 9), EDIT_OK);
    CHECK(edit_inst_get(&s, 0, IP_SWEEP_TIME, 0) == 7);
    CHECK_ST(edit_inst_adjust(&s, 1, IP_SWEEP_TIME, 0, 1), EDIT_WRONG_VOICE);

    /* Noise width. */
    CHECK(edit_inst_get(&s, 3, IP_NOISE_WIDTH, 0) == 15);
    CHECK_ST(edit_inst_adjust(&s, 3, IP_NOISE_WIDTH, 0, -1), EDIT_OK);
    CHECK(edit_inst_get(&s, 3, IP_NOISE_WIDTH, 0) == 7);
    CHECK(song_contains(&s, "gb:width=7"));
    CHECK_ST(edit_inst_adjust(&s, 3, IP_NOISE_WIDTH, 0, 1), EDIT_OK);
    CHECK_ST(edit_inst_adjust(&s, 0, IP_NOISE_WIDTH, 0, 1), EDIT_WRONG_VOICE);
    CHECK_ST(edit_inst_adjust(&s, 9, IP_VOL, 0, 1), EDIT_NOT_FOUND);

    CHECK(idempotent(&s, "instrument edits"));
    dump_song(&s, "instrument_edits");

    /* The extremes of every instrument range are oracle-accepted songs. */
    for (size_t i = 0; i < 4; i++) {
        edit_inst_adjust(&s, i, IP_VOL, 0, -99);
        edit_inst_adjust(&s, i, IP_LENGTH, 0, -99);
        edit_inst_adjust(&s, i, IP_LENGTH, 0, 1);
        edit_inst_adjust(&s, i, IP_ENV_LEVEL, 0, -99);
        edit_inst_adjust(&s, i, IP_ENV_PERIOD, 0, -99);
        edit_inst_adjust(&s, i, IP_ENV_DIR, 0, -99);
        edit_inst_adjust(&s, i, IP_DUTY, 0, -99);
        edit_inst_adjust(&s, i, IP_WAVE_VOL, 0, -99);
        edit_inst_adjust(&s, i, IP_NOISE_WIDTH, 0, -1);
    }
    dump_song(&s, "inst_min");
    for (size_t i = 0; i < 4; i++) {
        edit_inst_adjust(&s, i, IP_VOL, 0, 99);
        edit_inst_adjust(&s, i, IP_LENGTH, 0, 99);
        edit_inst_adjust(&s, i, IP_ENV_LEVEL, 0, 99);
        edit_inst_adjust(&s, i, IP_ENV_PERIOD, 0, 99);
        edit_inst_adjust(&s, i, IP_ENV_DIR, 0, 99);
        edit_inst_adjust(&s, i, IP_DUTY, 0, 99);
        edit_inst_adjust(&s, i, IP_WAVE_VOL, 0, 99);
        edit_inst_adjust(&s, i, IP_NOISE_WIDTH, 0, 1);
    }
    for (int k = 0; k < 16; k++) edit_inst_adjust(&s, 2, IP_WAVE_SAMPLE, k, 99);
    dump_song(&s, "inst_max");
    CHECK(idempotent(&s, "instrument extremes"));

    /* New instrument types, rename with reference rewriting, guarded delete. */
    {
        bax_song_t r;
        size_t idx, wv, nz;
        bax_song_init(&r);
        CHECK_ST(edit_inst_new_type(&r, BAX_VOICE_PULSE2, &idx), EDIT_OK);
        CHECK_ST(edit_inst_new_type(&r, BAX_VOICE_WAVE, &wv), EDIT_OK);
        CHECK_ST(edit_inst_new_type(&r, BAX_VOICE_NOISE, &nz), EDIT_OK);
        CHECK(r.instruments[idx].type == BAX_VOICE_PULSE2 && r.instruments[idx].duty_x1000 == 50000);
        CHECK(r.instruments[wv].type == BAX_VOICE_WAVE && r.instruments[wv].wave.count == 32);
        CHECK(r.instruments[nz].type == BAX_VOICE_NOISE && r.instruments[nz].noise_width == 15);
        CHECK(r.instruments[idx].env.present && r.instruments[idx].env.level == 15);
        CHECK(r.instruments[nz].env.present && r.instruments[nz].env.direction == BAX_ENV_DIR_FLAT);
        bax_song_free(&r);

        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst lead type=pulse1 duty=50\n"
                         "inst stab type=pulse2 duty=50\n"
                         "pat p = lead . .\n"
                         "seq s = p\n"
                         "channel 1 => inst lead seq s\n", &r));
        CHECK_ST(edit_inst_rename(&r, 0, "melody"), EDIT_OK);
        CHECK(song_contains(&r, "inst melody type=pulse1 duty=50"));
        CHECK(song_contains(&r, "pat p = melody . ."));
        CHECK(song_contains(&r, "channel 1 => inst melody seq s"));
        CHECK_ST(edit_inst_rename(&r, 0, "stab"), EDIT_NAME_TAKEN);
        CHECK_ST(edit_inst_delete(&r, 0), EDIT_INST_IN_USE); /* referenced by channel + hit */
        CHECK(r.instrument_count == 2);
        /* stab is unused: it can be deleted. */
        CHECK_ST(edit_inst_delete(&r, 1), EDIT_OK);
        CHECK(r.instrument_count == 1);
        CHECK(idempotent(&r, "instrument rename/delete"));
        bax_song_free(&r);
    }

    bax_song_free(&s);
}

static void test_edit_effects(void) {
    bax_song_t s;
    CHECK(parse_text("chip gameboy\nbpm 120\n"
                     "inst lead type=pulse1 duty=50 env=gb:12,down,1\n"
                     "effect wob = vib:4,8,sine,4,1\n"
                     "effect slim = vib:3,6\n"
                     "effect arpM = arp:4,7\n"
                     "effect arpFour = arp:4,7,10,14\n"
                     "effect slide = port:12\n"
                     "pat p = C4<vib:3,5>:2 D4\n"
                     "seq s = p\n"
                     "channel 1 => inst lead seq s\n", &s));
    CHECK(edit_effect_count(&s, BAX_EFFECT_VIBRATO) == 2);
    CHECK(edit_effect_count(&s, BAX_EFFECT_ARPEGGIO) == 2);
    int wob = edit_effect_nth(&s, BAX_EFFECT_VIBRATO, 0);
    int slim = edit_effect_nth(&s, BAX_EFFECT_VIBRATO, 1);
    int arpm = edit_effect_nth(&s, BAX_EFFECT_ARPEGGIO, 0);
    int arp4 = edit_effect_nth(&s, BAX_EFFECT_ARPEGGIO, 1);
    CHECK(wob >= 0 && slim >= 0 && arpm >= 0 && arp4 >= 0);
    CHECK(edit_effect_nth(&s, BAX_EFFECT_VIBRATO, 2) == -1);
    /* The inline <vib:3,5> effect is not a named effect and is never listed. */
    CHECK(edit_effect_count(&s, BAX_EFFECT_VIBRATO) == 2);

    CHECK(edit_vib_get(&s, (size_t)wob, 0) == 4 && edit_vib_get(&s, (size_t)wob, 1) == 8);
    CHECK_ST(edit_vib_adjust(&s, (size_t)wob, 0, 1), EDIT_OK);
    CHECK(song_contains(&s, "effect wob = vib:5,8,sine,4,1")); /* extra params kept */
    CHECK_ST(edit_vib_adjust(&s, (size_t)wob, 1, -100), EDIT_OK);
    CHECK(song_contains(&s, "effect wob = vib:5,1,sine,4,1"));
    CHECK_ST(edit_vib_adjust(&s, (size_t)wob, 2, 1), EDIT_OK);
    CHECK(song_contains(&s, "effect wob = vib:5,1,square,4,1"));
    CHECK_ST(edit_vib_adjust(&s, (size_t)wob, 0, 100), EDIT_OK);
    CHECK(edit_vib_get(&s, (size_t)wob, 0) == 15);
    CHECK_ST(edit_vib_adjust(&s, (size_t)slim, 2, 1), EDIT_OK); /* shape added to "vib:3,6" */
    CHECK(song_contains(&s, "effect slim = vib:3,6,square"));
    CHECK_ST(edit_vib_adjust(&s, (size_t)slim, 2, 99), EDIT_OK);
    CHECK(song_contains(&s, "effect slim = vib:3,6,saw"));
    CHECK_ST(edit_vib_adjust(&s, (size_t)arpm, 0, 1), EDIT_NOT_FOUND); /* not a vibrato */
    CHECK_ST(edit_vib_adjust(&s, 99, 0, 1), EDIT_NOT_FOUND);
    CHECK_ST(edit_vib_adjust(&s, (size_t)wob, 7, 1), EDIT_RANGE);

    CHECK_ST(edit_arp_adjust(&s, (size_t)arpm, 2, 10), EDIT_OK);
    CHECK(song_contains(&s, "effect arpM = arp:4,7,10"));
    CHECK_ST(edit_arp_adjust(&s, (size_t)arpm, 2, -50), EDIT_OK);
    CHECK(song_contains(&s, "effect arpM = arp:4,7\n")); /* third semitone off drops the field */
    CHECK_ST(edit_arp_adjust(&s, (size_t)arpm, 0, -1), EDIT_OK);
    CHECK(song_contains(&s, "effect arpM = arp:3,7\n"));
    CHECK_ST(edit_arp_adjust(&s, (size_t)arpm, 1, 100), EDIT_OK);
    CHECK(edit_arp_get(&s, (size_t)arpm, 1) == 24);
    /* Four semitones is more than this page edits: refused, unchanged. */
    char *before = write_text(&s);
    CHECK_ST(edit_arp_adjust(&s, (size_t)arp4, 0, 1), EDIT_EFFECT_PARAMS);
    char *after = write_text(&s);
    CHECK(strcmp(before, after) == 0);
    bax_free(before);
    bax_free(after);
    CHECK_ST(edit_arp_adjust(&s, (size_t)wob, 0, 1), EDIT_NOT_FOUND);

    size_t idx;
    CHECK_ST(edit_effect_new(&s, BAX_EFFECT_VIBRATO, &idx), EDIT_OK);
    CHECK(strcmp(s.effects[idx].name, "vib1") == 0);
    CHECK(song_contains(&s, "effect vib1 = vib:3,6,sine"));
    CHECK_ST(edit_effect_new(&s, BAX_EFFECT_ARPEGGIO, &idx), EDIT_OK);
    CHECK(strcmp(s.effects[idx].name, "arp1") == 0);
    CHECK_ST(edit_effect_new(&s, BAX_EFFECT_PORTAMENTO, &idx), EDIT_OK);
    CHECK(strcmp(s.effects[idx].name, "port1") == 0);
    CHECK(song_contains(&s, "effect port1 = port:96"));
    CHECK_ST(edit_effect_new(&s, BAX_EFFECT_BEND, &idx), EDIT_OK);
    CHECK(strcmp(s.effects[idx].name, "bend1") == 0);
    CHECK(song_contains(&s, "effect bend1 = bend:+12,exp,0,1"));
    CHECK_ST(edit_effect_new(&s, BAX_EFFECT_OTHER, &idx), EDIT_RANGE);
    CHECK(idempotent(&s, "effect edits"));
    dump_song(&s, "effect_edits");
    bax_song_free(&s);

    /* Every vibrato waveform and arpeggio range the page can write is
     * oracle-accepted (tools/test-composer.py verifies these files). */
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    size_t v, a;
    CHECK_ST(edit_effect_new(&s, BAX_EFFECT_VIBRATO, &v), EDIT_OK);
    CHECK_ST(edit_effect_new(&s, BAX_EFFECT_ARPEGGIO, &a), EDIT_OK);
    for (int w = 0; w < EDIT_VIB_WAVES; w++) {
        CHECK_ST(edit_vib_adjust(&s, v, 2, w == 0 ? -9 : 1), EDIT_OK);
        char fname[64];
        snprintf(fname, sizeof(fname), "vib_wave_%d", w);
        dump_song(&s, fname);
    }
    edit_vib_adjust(&s, v, 0, 99);
    edit_vib_adjust(&s, v, 1, 99);
    dump_song(&s, "vib_max");
    edit_arp_adjust(&s, a, 0, 99);
    edit_arp_adjust(&s, a, 1, 99);
    edit_arp_adjust(&s, a, 2, 99);
    dump_song(&s, "arp_max");
    bax_song_free(&s);
}

/* ------------------------------------------------------------------------ */
/* Edit: patterns                                                            */
/* ------------------------------------------------------------------------ */

static void test_edit_patterns(void) {
    bax_song_t s;
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    CHECK_ST(edit_pattern_editable(&s, 0), EDIT_OK);
    CHECK_ST(edit_pattern_editable(&s, 99), EDIT_NOT_FOUND);

    CHECK_ST(edit_pattern_set_note(&s, 0, 0, 60), EDIT_OK);
    CHECK(strcmp(tok(&s, 0, 0)->text, "C4") == 0 && tok(&s, 0, 0)->kind == BAX_TOKEN_NOTE);
    CHECK(tok(&s, 0, 0)->semitone == 0 && tok(&s, 0, 0)->octave == 4);
    CHECK(total_steps(&s, 0) == 16);
    CHECK(s.patterns[0].rhs == NULL);

    /* A longer note absorbs rests and keeps the pattern length. */
    CHECK_ST(edit_pattern_set_duration(&s, 0, 0, 4), EDIT_OK);
    CHECK(total_steps(&s, 0) == 16 && s.patterns[0].token_count == 13);
    CHECK(song_contains(&s, "pat p1 = C4:4 . . . . . . . . . . . .\n"));
    CHECK_ST(edit_pattern_set_note(&s, 0, 1, 62), EDIT_INSIDE_NOTE);
    CHECK_ST(edit_pattern_set_rest(&s, 0, 2), EDIT_INSIDE_NOTE);
    CHECK_ST(edit_pattern_set_effect(&s, 0, 3, NULL), EDIT_INSIDE_NOTE);
    /* Retuning a note keeps its length. */
    CHECK_ST(edit_pattern_set_note(&s, 0, 0, 64), EDIT_OK);
    CHECK(total_steps(&s, 0) == 16 && tok(&s, 0, 0)->duration == 4);
    CHECK_ST(edit_pattern_nudge(&s, 0, 0, 3), EDIT_OK);
    CHECK(strcmp(tok(&s, 0, 0)->text, "G4") == 0);
    CHECK_ST(edit_pattern_nudge(&s, 0, 0, 1), EDIT_OK);
    CHECK(strcmp(tok(&s, 0, 0)->text, "G#4") == 0);
    CHECK_ST(edit_pattern_nudge(&s, 0, 0, 1000), EDIT_OK);
    CHECK(strcmp(tok(&s, 0, 0)->text, "B8") == 0);
    CHECK_ST(edit_pattern_nudge(&s, 0, 4, 1), EDIT_NOT_NOTE);

    /* Shortening pads with rests; the next note does not move. */
    CHECK_ST(edit_pattern_set_note(&s, 0, 6, 67), EDIT_OK);
    CHECK_ST(edit_pattern_set_duration(&s, 0, 0, 2), EDIT_OK);
    CHECK(total_steps(&s, 0) == 16);
    step_cell_t cell;
    steps_layout_range(&s.patterns[0], 6, &cell, 1);
    CHECK(cell.kind == STEP_NOTE && cell.midi == 67);
    /* A longer note may not cover the next note. */
    char *before = write_text(&s);
    CHECK_ST(edit_pattern_set_duration(&s, 0, 0, 7), EDIT_OVERLAP);
    char *after = write_text(&s);
    CHECK(strcmp(before, after) == 0);
    bax_free(before);
    bax_free(after);
    CHECK_ST(edit_pattern_set_duration(&s, 0, 0, 0), EDIT_RANGE);
    CHECK_ST(edit_pattern_set_duration(&s, 0, 0, EDIT_NOTE_MAX_DURATION + 1), EDIT_RANGE);
    CHECK_ST(edit_pattern_set_duration(&s, 0, 3, 2), EDIT_NOT_NOTE);

    /* Rest and hold replace a note without moving later steps. */
    CHECK_ST(edit_pattern_set_hold(&s, 0, 0), EDIT_OK);
    CHECK(total_steps(&s, 0) == 16 && tok(&s, 0, 0)->kind == BAX_TOKEN_HOLD);
    CHECK_ST(edit_pattern_set_rest(&s, 0, 0), EDIT_OK);
    CHECK_ST(edit_pattern_set_rest(&s, 0, 99), EDIT_RANGE);

    /* Effects: named effects only, notes only. */
    size_t vib;
    CHECK_ST(edit_effect_new(&s, BAX_EFFECT_VIBRATO, &vib), EDIT_OK);
    CHECK_ST(edit_pattern_set_note(&s, 0, 2, 62), EDIT_OK);
    CHECK_ST(edit_pattern_set_effect(&s, 0, 2, "vib1"), EDIT_OK);
    CHECK(song_contains(&s, "D4<vib1>"));
    CHECK_ST(edit_pattern_set_effect(&s, 0, 2, "nope"), EDIT_NOT_FOUND);
    CHECK_ST(edit_pattern_set_effect(&s, 0, 3, "vib1"), EDIT_NOT_NOTE);
    CHECK_ST(edit_pattern_set_duration(&s, 0, 2, 3), EDIT_OK);
    CHECK(song_contains(&s, "D4<vib1>:3"));
    CHECK_ST(edit_pattern_set_note(&s, 0, 2, 65), EDIT_OK); /* retune keeps effect + length */
    CHECK(song_contains(&s, "F4<vib1>:3"));
    CHECK_ST(edit_pattern_set_effect(&s, 0, 2, ""), EDIT_OK);
    CHECK(song_contains(&s, "F4:3"));
    CHECK(idempotent(&s, "pattern edits"));

    /* Append at the end and resize. */
    size_t n = total_steps(&s, 0);
    CHECK_ST(edit_pattern_set_note(&s, 0, n, 70), EDIT_OK);
    CHECK(total_steps(&s, 0) == n + 1);
    CHECK_ST(edit_pattern_set_note(&s, 0, n + 5, 70), EDIT_RANGE);
    CHECK_ST(edit_pattern_resize(&s, 0, 20), EDIT_OK);
    CHECK(total_steps(&s, 0) == 20);
    CHECK_ST(edit_pattern_resize(&s, 0, 0), EDIT_RANGE);
    CHECK_ST(edit_pattern_resize(&s, 0, EDIT_PAT_MAX_STEPS + 1), EDIT_RANGE);
    CHECK_ST(edit_pattern_resize(&s, 0, 4), EDIT_INSIDE_NOTE); /* step 4 is inside F4:3? no: see below */
    bax_song_free(&s);

    /* Resize cuts at a cell boundary, never through a note. */
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    CHECK_ST(edit_pattern_set_note(&s, 0, 6, 60), EDIT_OK);
    CHECK_ST(edit_pattern_set_duration(&s, 0, 6, 4), EDIT_OK);
    CHECK_ST(edit_pattern_resize(&s, 0, 8), EDIT_INSIDE_NOTE);
    CHECK_ST(edit_pattern_resize(&s, 0, 6), EDIT_OK);
    CHECK(total_steps(&s, 0) == 6);
    CHECK_ST(edit_pattern_resize(&s, 0, 10), EDIT_OK);
    CHECK(total_steps(&s, 0) == 10);
    CHECK_ST(edit_pattern_set_note(&s, 0, 9, 72), EDIT_OK);
    /* Growing a note at the end of the pattern extends the pattern. */
    CHECK_ST(edit_pattern_set_duration(&s, 0, 9, 3), EDIT_OK);
    CHECK(total_steps(&s, 0) == 12);
    CHECK(idempotent(&s, "resize"));

    /* Named hits. */
    CHECK_ST(edit_pattern_set_hit(&s, 3, 0, "hat"), EDIT_OK);
    CHECK(tok(&s, 3, 0)->kind == BAX_TOKEN_INLINE_INST && strcmp(tok(&s, 3, 0)->text, "hat") == 0);
    CHECK_ST(edit_pattern_set_hit(&s, 3, 0, "nope"), EDIT_NOT_FOUND);
    CHECK_ST(edit_pattern_set_hit(&s, 3, 0, "bad name"), EDIT_RANGE);
    CHECK_ST(edit_pattern_set_duration(&s, 3, 0, 2), EDIT_NOT_NOTE);
    CHECK(song_contains(&s, "pat p4 = hat . . ."));
    step_cell_t hc;
    steps_layout_range(&s.patterns[3], 0, &hc, 1);
    CHECK(hc.kind == STEP_HIT);
    CHECK(idempotent(&s, "hits"));

    /* A new pattern and a noise-voice note. */
    size_t np;
    CHECK_ST(edit_pattern_new(&s, &np), EDIT_OK);
    CHECK(np == 4 && strcmp(s.patterns[np].name, "p5") == 0 && total_steps(&s, np) == 16);
    CHECK(idempotent(&s, "new pattern"));
    dump_song(&s, "pattern_edits");
    bax_song_free(&s);

    /* A note may extend into trailing rests even at EDIT_PAT_MAX_STEPS;
     * extending past the end is still refused. */
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    CHECK_ST(edit_pattern_resize(&s, 0, EDIT_PAT_MAX_STEPS), EDIT_OK);
    CHECK(total_steps(&s, 0) == EDIT_PAT_MAX_STEPS);
    CHECK_ST(edit_pattern_set_note(&s, 0, 252, 60), EDIT_OK);
    CHECK_ST(edit_pattern_set_duration(&s, 0, 252, 4), EDIT_OK); /* absorbs rests 253-255 */
    CHECK(total_steps(&s, 0) == EDIT_PAT_MAX_STEPS);
    CHECK_ST(edit_pattern_set_duration(&s, 0, 252, 5), EDIT_RANGE); /* would reach 257 */
    bax_song_free(&s);

    /* Constructs the grid cannot show are refused with a named reason and left alone. */
    static const struct {
        const char *rhs;
        edit_status_t want;
    } refuse[] = {
        { "(C4 D4)*2 E4", EDIT_PAT_TOKEN },   /* group repeat */
        { "C4*2 D4", EDIT_PAT_TOKEN },         /* token repeat */
        { "C4:1 D4", EDIT_PAT_SYNTAX },        /* explicit :1 would be rewritten */
        { "kick<fx> . .", EDIT_PAT_TOKEN },    /* hit with an effect */
    };
    for (size_t i = 0; i < sizeof(refuse) / sizeof(refuse[0]); i++) {
        char text[256];
        snprintf(text, sizeof(text), "chip gameboy\nbpm 120\npat p = %s\n", refuse[i].rhs);
        CHECK(parse_text(text, &s));
        char *b = write_text(&s);
        CHECK_ST(edit_pattern_editable(&s, 0), refuse[i].want);
        CHECK_ST(edit_pattern_set_note(&s, 0, 0, 60), refuse[i].want);
        CHECK_ST(edit_pattern_set_rest(&s, 0, 0), refuse[i].want);
        CHECK_ST(edit_pattern_set_duration(&s, 0, 0, 2), refuse[i].want);
        CHECK_ST(edit_pattern_resize(&s, 0, 4), refuse[i].want);
        char *a = write_text(&s);
        CHECK(strcmp(b, a) == 0); /* never silently simplified */
        CHECK(contains(a, refuse[i].rhs));
        bax_free(a);
        bax_free(b);
        bax_song_free(&s);
    }

    /* A plain hand-written pattern is editable and keeps its other steps. */
    CHECK(parse_text("chip gameboy\nbpm 120\ninst lead type=pulse1 duty=50\n"
                     "inst bass type=wave volume=90\n"
                     "pat p = inst bass C4:2 . vol:7 E4 - hat\n", &s));
    CHECK_ST(edit_pattern_editable(&s, 0), EDIT_OK);
    CHECK_ST(edit_pattern_set_note(&s, 0, 2, 67), EDIT_OK); /* replace the rest */
    CHECK(song_contains(&s, "pat p = inst bass C4:2 G4 vol:7 E4 - hat"));
    CHECK_ST(edit_pattern_set_rest(&s, 0, 0), EDIT_OK);      /* note:2 -> rest + rest */
    CHECK(song_contains(&s, "pat p = inst bass . . G4 vol:7 E4 - hat"));
    CHECK(idempotent(&s, "hand-written pattern"));
    bax_song_free(&s);

    /* The note's own instrument switch: set, read back, replace and clear. */
    CHECK(parse_text("chip gameboy\nbpm 120\ninst lead type=pulse1 duty=50\n"
                     "inst bass type=wave volume=90\n"
                     "pat p = C4:2 . E4\n", &s));
    CHECK(strcmp(edit_pattern_inst_at(&s.patterns[0], 0), "") == 0);
    CHECK_ST(edit_pattern_set_inst(&s, 0, 0, "bass"), EDIT_OK);
    CHECK(song_contains(&s, "pat p = inst bass C4:2 . E4"));
    CHECK(strcmp(edit_pattern_inst_at(&s.patterns[0], 0), "bass") == 0);
    CHECK(strcmp(edit_pattern_inst_at(&s.patterns[0], 2), "") == 0);
    CHECK_ST(edit_pattern_set_inst(&s, 0, 0, "lead"), EDIT_OK); /* replace in place */
    CHECK(song_contains(&s, "pat p = inst lead C4:2 . E4"));
    CHECK_ST(edit_pattern_set_inst(&s, 0, 1, "lead"), EDIT_INSIDE_NOTE); /* a held step */
    CHECK_ST(edit_pattern_set_inst(&s, 0, 2, "nope"), EDIT_NOT_FOUND);
    CHECK_ST(edit_pattern_set_inst(&s, 0, 0, ""), EDIT_OK);      /* back to the default */
    CHECK(song_contains(&s, "pat p = C4:2 . E4"));
    CHECK(idempotent(&s, "instrument switch"));
    bax_song_free(&s);

    /* Rename: the pattern and every reference (sequence, section part, channel). */
    CHECK(parse_text("chip gameboy\nbpm 120\ninst lead type=pulse1 duty=50\n"
                     "pat riff = C4 . E4 .\npat fill = G4 . . .\n"
                     "seq s = riff fill riff\nchannel 1 => inst lead seq s\n", &s));
    CHECK_ST(edit_pattern_rename(&s, 0, "verse"), EDIT_OK);
    CHECK(strcmp(s.patterns[0].name, "verse") == 0);
    CHECK(strcmp(s.sequences[0].items[0].pattern_name, "verse") == 0);
    CHECK(strcmp(s.sequences[0].items[2].pattern_name, "verse") == 0);
    CHECK(strcmp(s.sequences[0].items[1].pattern_name, "fill") == 0);
    CHECK(song_contains(&s, "seq s = verse fill verse"));
    CHECK(idempotent(&s, "renamed pattern"));
    CHECK_ST(edit_pattern_rename(&s, 0, "fill"), EDIT_NAME_TAKEN);
    CHECK_ST(edit_pattern_rename(&s, 0, "1bad"), EDIT_NAME_SHAPE);
    CHECK_ST(edit_pattern_rename(&s, 0, "with space"), EDIT_NAME_SHAPE);
    CHECK_ST(edit_pattern_rename(&s, 0, "e1"), EDIT_NAME_SHAPE); /* would read as a note */
    CHECK_ST(edit_pattern_rename(&s, 0, "verse"), EDIT_OK);      /* same name: no-op */
    bax_song_free(&s);
    /* A `channel => pat <refs>` list follows the rename, modifiers included. */
    CHECK(parse_text("chip gameboy\nbpm 120\ninst lead type=pulse1 duty=50\n"
                     "pat riff = C4 . E4 .\npat fill = G4 . . .\n"
                     "channel 1 => inst lead pat riff:oct(1)\n", &s));
    CHECK_ST(edit_pattern_rename(&s, 0, "verse"), EDIT_OK);
    CHECK(strcmp(s.channels[0].ref_names[0], "verse:oct(1)") == 0);
    CHECK(song_contains(&s, "channel 1 => inst lead pat verse:oct(1)"));
    bax_song_free(&s);
}

/* ------------------------------------------------------------------------ */
/* Edit: sequences, channels, mix                                            */
/* ------------------------------------------------------------------------ */

static void test_edit_sequences(void) {
    bax_song_t s;
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);

    size_t seq;
    CHECK_ST(edit_channel_chain(&s, 0, &seq), EDIT_OK);
    CHECK(seq == 0 && s.sequences[0].item_count == 1);
    CHECK(edit_channel_first_pattern(&s, 0) == 0 && edit_channel_first_pattern(&s, 3) == 3);
    CHECK(edit_channel_inst_index(&s, 2) == 2);

    CHECK_ST(edit_seq_insert(&s, 0, 1, 1), EDIT_OK);
    CHECK_ST(edit_seq_insert(&s, 0, 2, 2), EDIT_OK);
    CHECK(song_contains(&s, "seq s1 = p1 p2 p3\n"));
    CHECK_ST(edit_seq_move(&s, 0, 0, 2), EDIT_OK);
    CHECK(song_contains(&s, "seq s1 = p2 p3 p1\n"));
    CHECK_ST(edit_seq_move(&s, 0, 2, 0), EDIT_OK);
    CHECK(song_contains(&s, "seq s1 = p1 p2 p3\n"));
    CHECK_ST(edit_seq_move(&s, 0, 1, 9), EDIT_RANGE);
    CHECK_ST(edit_seq_set_pattern(&s, 0, 1, 3), EDIT_OK);
    CHECK(song_contains(&s, "seq s1 = p1 p4 p3\n"));
    CHECK_ST(edit_seq_remove(&s, 0, 1), EDIT_OK);
    CHECK(song_contains(&s, "seq s1 = p1 p3\n"));
    CHECK_ST(edit_seq_remove(&s, 0, 5), EDIT_RANGE);
    CHECK_ST(edit_seq_insert(&s, 0, 9, 0), EDIT_RANGE);
    CHECK_ST(edit_seq_insert(&s, 0, 0, 99), EDIT_NOT_FOUND);

    CHECK_ST(edit_seq_set_oct(&s, 0, 1, 1), EDIT_OK);
    CHECK(song_contains(&s, "seq s1 = p1 p3:oct(1)\n"));
    CHECK(s.sequences[0].items[1].oct_offset == 1);
    CHECK_ST(edit_seq_set_oct(&s, 0, 1, -2), EDIT_OK);
    CHECK(song_contains(&s, "seq s1 = p1 p3:oct(-2)\n"));
    CHECK_ST(edit_seq_set_pattern(&s, 0, 1, 1), EDIT_OK); /* modifiers stay */
    CHECK(song_contains(&s, "seq s1 = p1 p2:oct(-2)\n"));
    CHECK_ST(edit_seq_set_oct(&s, 0, 1, 0), EDIT_OK);
    CHECK(song_contains(&s, "seq s1 = p1 p2\n"));
    CHECK_ST(edit_seq_set_oct(&s, 0, 1, 4), EDIT_RANGE);
    CHECK_ST(edit_seq_set_oct(&s, 0, 7, 1), EDIT_RANGE);
    CHECK(idempotent(&s, "sequence edits"));
    CHECK_ST(edit_seq_set_oct(&s, 0, 1, EDIT_OCT_OFFSET_MIN), EDIT_OK);
    dump_song(&s, "oct_min");
    CHECK_ST(edit_seq_set_oct(&s, 0, 1, EDIT_OCT_OFFSET_MAX), EDIT_OK);
    dump_song(&s, "oct_max");
    CHECK_ST(edit_seq_set_oct(&s, 0, 1, 0), EDIT_OK);

    size_t ns;
    CHECK_ST(edit_seq_new(&s, &ns), EDIT_OK);
    CHECK(strcmp(s.sequences[ns].name, "s5") == 0);
    CHECK_ST(edit_channel_bind_seq(&s, 1, ns), EDIT_OK);
    CHECK_ST(edit_channel_chain(&s, 1, &seq), EDIT_OK);
    CHECK(seq == ns && edit_channel_first_pattern(&s, 1) == -1);
    CHECK_ST(edit_seq_insert(&s, ns, 0, 1), EDIT_OK);
    CHECK(edit_channel_first_pattern(&s, 1) == 1);
    CHECK(song_contains(&s, "channel 2 => inst harmony seq s5"));
    CHECK_ST(edit_channel_set_inst(&s, 1, 3), EDIT_OK);
    CHECK(song_contains(&s, "channel 2 => inst hat seq s5"));
    CHECK_ST(edit_channel_set_inst(&s, 1, 9), EDIT_NOT_FOUND);
    CHECK_ST(edit_channel_bind_seq(&s, 9, 0), EDIT_RANGE);
    CHECK_ST(edit_channel_bind_seq(&s, 1, 99), EDIT_NOT_FOUND);
    CHECK(idempotent(&s, "channel edits"));
    dump_song(&s, "chain_edits");
    bax_song_free(&s);

    /* Repeats on a tile are refused, not rewritten. */
    CHECK(parse_text("chip gameboy\nbpm 120\ninst a type=pulse1 duty=50 env=gb:12,down,1\n"
                     "pat p = C4 . . .\nseq s = p*2 p:inst(a)\nchannel 1 => inst a seq s\n", &s));
    char *b = write_text(&s);
    CHECK_ST(edit_seq_set_oct(&s, 0, 0, 1), EDIT_SEQ_REPEAT);
    char *a = write_text(&s);
    CHECK(strcmp(a, b) == 0);
    CHECK_ST(edit_seq_set_oct(&s, 0, 1, 1), EDIT_OK);
    CHECK(song_contains(&s, "seq s = p*2 p:inst(a):oct(1)\n"));
    bax_free(a);
    bax_free(b);
    bax_song_free(&s);

    /* Channel binding shapes the chain editor refuses (named reasons). */
    CHECK(parse_text("chip gameboy\nbpm 120\ninst a type=pulse1 duty=50 env=gb:12,down,1\n"
                     "pat p = C4 . . .\nseq s = p\nseq t = p\n"
                     "channel 1 => inst a seq s t\n"
                     "channel 2 => inst a seq s:oct(1)\n"
                     "channel 3 => inst a pat p\n", &s));
    CHECK_ST(edit_channel_chain(&s, 0, &seq), EDIT_CHANNEL_MULTI);
    CHECK_ST(edit_channel_chain(&s, 1, &seq), EDIT_CHANNEL_MODS);
    CHECK_ST(edit_channel_chain(&s, 2, &seq), EDIT_CHANNEL_PAT);
    CHECK_ST(edit_channel_chain(&s, 3, &seq), EDIT_NO_SEQUENCE);
    CHECK(edit_channel_first_pattern(&s, 2) == 0);
    strncpy(s.channels[3].role, "mel", sizeof(s.channels[3].role) - 1);
    CHECK_ST(edit_channel_chain(&s, 3, &seq), EDIT_CHANNEL_ROLE);
    CHECK_ST(edit_channel_bind_seq(&s, 3, 0), EDIT_CHANNEL_ROLE);
    bax_song_free(&s);
}

/* ------------------------------------------------------------------------ */
/* Edit: sections + forms (feature 012)                                      */
/* ------------------------------------------------------------------------ */

static void test_edit_sections_forms(void) {
    bax_song_t s;
    bax_song_init(&s); /* edit_new_song builds on an initialised, empty song */
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    CHECK(edit_song_editable(&s) == EDIT_OK);
    CHECK_ST(edit_song_make_sectional(&s), EDIT_OK);
    CHECK(s.section_count == 1);
    CHECK(s.form_count == 1);
    CHECK(s.channel_auto_form);
    CHECK(strcmp(s.sections[0].name, "section1") == 0);
    CHECK(s.sections[0].part_count == BAX_MAX_CHANNELS);
    CHECK(strcmp(s.forms[0].name, "f1") == 0);
    CHECK(s.forms[0].section_count == 1);
    bax_song_free(&s);
    /* Ensure allocator is clean for subsequent tests. */
    bax_mem_use_libc();
}

/* The named role part of a section (parts resolve by role name). */
static bax_section_part_t *test_role_part(bax_song_t *s, const char *sec_name, const char *role) {
    for (size_t k = 0; k < s->section_count; k++) {
        if (strcmp(s->sections[k].name, sec_name) != 0) continue;
        for (size_t i = 0; i < s->sections[k].part_count; i++)
            if (strcmp(s->sections[k].parts[i].part_name, role) == 0) return &s->sections[k].parts[i];
    }
    return NULL;
}

static void test_mix(void) {
    mix_state_t m;
    mix_reset(&m);
    CHECK(mix_audible_mask(&m) == 0x0F);
    mix_toggle_mute(&m, 1);
    CHECK(mix_audible_mask(&m) == 0x0D);
    mix_toggle_solo(&m, 2);
    CHECK(mix_audible_mask(&m) == 0x04);
    mix_toggle_solo(&m, 1); /* exclusive: unsolos 2; solo overrides mute */
    CHECK(mix_audible_mask(&m) == 0x02);
    mix_toggle_mute(&m, 1);
    CHECK(mix_audible_mask(&m) == 0x02);
    mix_toggle_solo(&m, 1); /* unsolo 1 -> all audible again */
    CHECK(mix_audible_mask(&m) == 0x0F);
    mix_toggle_mute(&m, 9); /* out of range: ignored */
    CHECK(m.mute == 0);
    mix_toggle_solo(&m, 9);
    CHECK(m.solo == 0);
    mix_reset(&m);
    CHECK(m.mute == 0 && m.solo == 0);
}

/* ------------------------------------------------------------------------ */
/* Controller scenario                                                       */
/* ------------------------------------------------------------------------ */

static uint32_t g_now;

static void press(composer_t *c, ctl_button_t b) {
    g_now += 10;
    composer_button(c, b, 1, g_now);
    g_now += 10;
    composer_button(c, b, 0, g_now);
}

static void turn(composer_t *c, ctl_encoder_t e, int d) {
    composer_encoder(c, e, d);
}

/* Builder edges: K3 selects and cycles instead of appending, removing a
 * section a form still plays is refused, and changing the active form keeps the
 * auto-form instrument assignments. */
static void test_builder_edges(void) {
    bax_song_t s;
    CHECK(parse_text("chip gameboy\nbpm 120\n"
                     "inst lead type=pulse1 duty=50\n"
                     "inst arp type=pulse2 duty=25\n"
                     "pat mel_a = C4 . E4 .\npat mel_b = D4 . F4 .\n"
                     "pat harm_a = E4 . . .\n"
                     "section intro use mel_a harm_a . .\n"
                     "section verse use mel_a harm_a . .\n"
                     "form main = intro verse\n"
                     "channel auto form main inst=lead|arp|lead|arp\n", &s));
    composer_t c;
    composer_init(&c, &s);
    g_now += 100;
    if (composer_page(&c) != PG_SONG || s.section_count != 2) {
        CHECK(0);
        bax_song_free(&s);
        return;
    }

    /* One tile in the mel lane: the first turn only selects it, then turns
     * cycle that tile's pattern. No tile is appended and sec_pat stays valid.
     * (Feature 013: the tile cursor is K1; CURSOR/PAGE move the grid.) */
    {
        bax_section_part_t *mel = test_role_part(&s, "intro", "mel");
        CHECK(mel && mel->pattern_count == 1);
        if (mel) {
            /* One-tile lane: a plain turn only moves the cursor (tile -> the
               "+" append slot -> back). It never edits and never appends. */
            turn(&c, ENC_K1, 1); /* select tile 0 */
            CHECK(c.sec_pat == 0);
            CHECK(strcmp(mel->patterns[0], "mel_a") == 0);
            turn(&c, ENC_K1, 1); /* the "+" slot */
            CHECK(c.sec_pat == 1 && mel->pattern_count == 1);
            CHECK(strcmp(mel->patterns[0], "mel_a") == 0);
            turn(&c, ENC_K1, -1); /* back to the tile */
            CHECK(c.sec_pat == 0 && mel->pattern_count == 1);
            /* EDIT+K1 cycles the selected tile's pattern, clamped: turning back
               and forth changes that tile instead of appending tiles. */
            composer_button(&c, BTN_EDIT, 1, 0);
            turn(&c, ENC_K1, 1);
            composer_button(&c, BTN_EDIT, 0, 0);
            CHECK(mel->pattern_count == 1 && c.sec_pat == 0);
            CHECK(strcmp(mel->patterns[0], "mel_a") != 0);
            composer_button(&c, BTN_EDIT, 1, 0);
            turn(&c, ENC_K1, -1);
            turn(&c, ENC_K1, 1);
            composer_button(&c, BTN_EDIT, 0, 0);
            CHECK(mel->pattern_count == 1 && c.sec_pat == 0);
            /* EDIT+K1 on the "+" slot appends a tile. */
            turn(&c, ENC_K1, 1); /* to "+" */
            CHECK(c.sec_pat == 1 && mel->pattern_count == 1);
            composer_button(&c, BTN_EDIT, 1, 0);
            turn(&c, ENC_K1, 1);
            composer_button(&c, BTN_EDIT, 0, 0);
            CHECK(mel->pattern_count == 2);
            CHECK(c.sec_pat == 1);
        }
    }

    /* Three tiles in one role: the cursor reaches the middle tile, navigation
       leaves the patterns untouched, and EDIT+K1 edits only the selected tile. */
    {
        bax_song_t s3;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst lead type=pulse1 duty=50\n"
                         "pat a1 = C4 . . .\npat a2 = D4 . . .\npat a3 = E4 . . .\n"
                         "section intro use a1 . . .\n"
                         "form main = intro\n"
                         "channel auto form main inst=lead|lead|lead|lead\n", &s3));
        composer_t c3;
        composer_init(&c3, &s3);
        g_now += 100;
        bax_section_part_t *pm = test_role_part(&s3, "intro", "mel");
        CHECK(pm != NULL);
        if (pm) {
            CHECK_ST(edit_section_insert_pattern(&s3, 0, 0, 1, 1), EDIT_OK);
            CHECK_ST(edit_section_insert_pattern(&s3, 0, 0, 2, 2), EDIT_OK);
            CHECK(pm->pattern_count == 3);
            c3.sec_pat = -1;
            turn(&c3, ENC_K1, 1); /* tile 0 */
            CHECK(c3.sec_pat == 0);
            turn(&c3, ENC_K1, 1); /* tile 1: the middle tile */
            CHECK(c3.sec_pat == 1);
            turn(&c3, ENC_K1, 1); /* tile 2 */
            CHECK(c3.sec_pat == 2);
            turn(&c3, ENC_K1, -1); /* back to the middle tile */
            CHECK(c3.sec_pat == 1);
            /* Navigation changed nothing. */
            CHECK(strcmp(pm->patterns[0], "a1") == 0);
            CHECK(strcmp(pm->patterns[1], "a2") == 0);
            CHECK(strcmp(pm->patterns[2], "a3") == 0);
            /* Editing the middle tile changes only that tile. */
            composer_button(&c3, BTN_EDIT, 1, 0);
            turn(&c3, ENC_K1, 1);
            composer_button(&c3, BTN_EDIT, 0, 0);
            CHECK(c3.sec_pat == 1);
            CHECK(strcmp(pm->patterns[0], "a1") == 0);
            CHECK(strcmp(pm->patterns[1], "a2") != 0);
            CHECK(strcmp(pm->patterns[2], "a3") == 0);
        }
        bax_song_free(&s3);
    }

    /* A section a form still lists cannot be removed, and the refusal leaves
     * the song untouched. */
    {
        size_t before = s.section_count;
        CHECK_ST(edit_section_remove(&s, 0), EDIT_SECTION_USED);
        CHECK(s.section_count == before);
        CHECK(s.forms[0].section_count == 2);
    }

    /* Switching the active form keeps the instrument assignments (the song is
     * already sectional, so this is not the initial conversion). */
    {
        size_t f2 = 0;
        CHECK_ST(edit_auto_form_set_inst(&s, 0, "arp"), EDIT_OK);
        CHECK(edit_auto_form_inst_index(&s, 0) == 1);
        CHECK_ST(edit_form_new(&s, &f2), EDIT_OK);
        CHECK_ST(edit_form_insert(&s, f2, 0, 0), EDIT_OK);
        CHECK_ST(edit_auto_form_set(&s, f2), EDIT_OK);
        CHECK(edit_auto_form_inst_index(&s, 0) == 1); /* still "arp", not reset to "lead" */
        CHECK(strcmp(s.auto_form_name, s.forms[f2].name) == 0);
    }

    bax_song_free(&s);
}

static void key(composer_t *c, int k) {
    composer_note_key(c, k, 1);
    composer_note_key(c, k, 0);
}

/* ------------------------------------------------------------------------ */
/* Pattern audition view ("PLAY: THIS PATTERN")                              */
/* ------------------------------------------------------------------------ */

static void test_solo_song(void) {
    bax_song_t s;
    bax_song_init(&s);
    CHECK(parse_text("chip gameboy\nbpm 120\ninst lead type=pulse1 duty=50\n"
                     "inst bass type=wave volume=90\n"
                     "pat p1 = C4 . E4 .\npat p2 = G3 . . .\n"
                     "seq s1 = p1 p2\nseq s2 = p2\n"
                     "channel 1 => inst lead seq s1\nchannel 2 => inst bass seq s2\n", &s));

    solo_song_t solo;
    CHECK(solo_song_build(&s, 0, 0, "", &solo) == 1);
    /* Only the chosen channel plays, and only the chosen pattern. */
    CHECK(solo.view.sequence_count == 1 && solo.view.sequences == &solo.seq);
    CHECK(solo.seq.item_count == 1 && strcmp(solo.seq.items[0].pattern_name, "p1") == 0);
    CHECK(solo.view.channel_auto_form == false);
    CHECK(solo.view.section_count == 0 && solo.view.form_count == 0);
    CHECK(solo.view.channels[0].ref_count == 1 &&
          strcmp(solo.view.channels[0].ref_names[0], solo.seq.name) == 0);
    CHECK(solo.view.channels[1].ref_count == 0);
    CHECK(strcmp(solo.view.channels[0].default_inst, "lead") == 0);
    /* The real song is untouched. */
    CHECK(strcmp(s.channels[0].ref_names[0], "s1") == 0 && s.sequence_count == 2);

    /* A channel with no instrument borrows the audition's, so the view is audible. */
    solo_song_t bare;
    CHECK(solo_song_build(&s, 0, 2, "bass", &bare) == 1);
    CHECK(strcmp(bare.view.channels[2].default_inst, "bass") == 0);

    /* The view compiles: one pattern's events, all on the chosen channel. */
    gb_song_blob_t blob;
    char err[96];
    CHECK(gb_blob_build(&solo.view, 44100u, &blob, err, sizeof(err)));
    CHECK(blob.event_count > 0 && blob.total_frames > 0);
    {
        uint32_t i;
        int other = 0;
        for (i = 0; i < blob.event_count; i++) {
            if (blob.events[i].channel != 0) other++;
        }
        CHECK(other == 0);
    }
    /* Playing the whole song has more events than the one pattern. */
    {
        gb_song_blob_t full;
        CHECK(gb_blob_build(&s, 44100u, &full, err, sizeof(err)));
        CHECK(full.event_count > blob.event_count);
        gb_blob_free(&full);
    }
    gb_blob_free(&blob);

    CHECK(solo_song_build(&s, 5, 0, "", &solo) == 0); /* no such pattern */
    CHECK(solo_song_build(&s, 0, 9, "", &solo) == 0); /* no such channel */
    bax_song_free(&s);
}

static int toast_is(const composer_t *c, const char *text) {
    const char *t = composer_toast(c, g_now);
    return t && strcmp(t, text) == 0;
}

static void test_controller(void) {
    bax_song_t s;
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    composer_t c;
    composer_init(&c, &s);
    g_now = 1000;
    CHECK(composer_page(&c) == PG_SONG && c.channel == 0 && c.pat == 0 && c.inst == 0);
    CHECK(c.redraw & CW_ALL);
    composer_take_events(&c);

    /* Song: tempo knob (fine, then coarse via the FINE encoder). */
    turn(&c, ENC_K1, 1);
    CHECK(s.bpm == 121);
    CHECK(composer_take_events(&c) & CEV_MODEL_CHANGED);
    turn(&c, ENC_FINE, 1);
    CHECK(c.coarse && toast_is(&c, "STEP: COARSE (X5)"));
    turn(&c, ENC_K1, 2);
    CHECK(s.bpm == 131);
    turn(&c, ENC_FINE, -1);
    CHECK(!c.coarse);
    turn(&c, ENC_K2, -8);
    CHECK(s.steps_per_bar == 8);
    turn(&c, ENC_K4, 1); /* channel 1 instrument -> harmony */
    CHECK(strcmp(s.channels[0].default_inst, "harmony") == 0 && c.inst == 1);
    turn(&c, ENC_K4, -1);
    CHECK(strcmp(s.channels[0].default_inst, "lead") == 0);
    turn(&c, ENC_PAGE, 1); /* unused on Song: on-screen response */
    CHECK(toast_is(&c, "PAGE: UNUSED HERE"));

    /* Raw ids route through the T034 button map (all 14 mapped). */
    composer_raw_button(&c, 5, 1, g_now); /* raw 5 = LFO */
    CHECK(composer_page(&c) == PG_LFO);
    composer_take_events(&c);
    composer_raw_button(&c, 12, 1, g_now); /* raw 12 = PLAY */
    composer_raw_button(&c, 12, 0, g_now);
    CHECK(composer_take_events(&c) == CEV_PLAY_TOGGLE);
    press(&c, BTN_REC);
    CHECK(toast_is(&c, "REC: COMING IN 007"));
    press(&c, BTN_SAVE);
    CHECK(toast_is(&c, "SAVE: NEEDS STORE (006)"));
    press(&c, BTN_EDIT); /* EDIT has no job on Song */
    CHECK(toast_is(&c, "EDIT: UNUSED HERE"));
    composer_tick(&c, g_now + COMPOSER_TOAST_MS + 1);
    CHECK(composer_toast(&c, g_now + COMPOSER_TOAST_MS + 1) == NULL);
    g_now += COMPOSER_TOAST_MS + 10;

    /* Navigation: SEQ cycles, HOME backs out, hold HOME shows help. */
    press(&c, BTN_SEQ);
    CHECK(composer_page(&c) == PG_SEQUENCE);
    press(&c, BTN_SEQ);
    CHECK(composer_page(&c) == PG_PATTERN);
    composer_take_events(&c);

    /* Pattern: note keys enter notes and audition. */
    composer_note_key(&c, 7, 1); /* F3 + 7 = C4 */
    CHECK(strcmp(tok(&s, 0, 0)->text, "C4") == 0);
    CHECK(c.step == 1);
    uint8_t ev = composer_take_events(&c);
    CHECK((ev & CEV_AUDITION_ON) && (ev & CEV_MODEL_CHANGED) && c.audition_midi == 60 && c.audition_inst == 0);
    composer_note_key(&c, 7, 0);
    CHECK(composer_take_events(&c) == CEV_AUDITION_OFF);
    press(&c, BTN_OCT_UP);
    key(&c, 9); /* F3 + 9 + 12 = D#4+... = 74 (D5) */
    CHECK(strcmp(tok(&s, 0, 1)->text, "D5") == 0 && c.step == 2);
    press(&c, BTN_OCT_DOWN);
    press(&c, BTN_OCT_DOWN);
    CHECK(c.octave == -1);
    press(&c, BTN_OCT_UP);
    /* EDIT + key: place a note and stay. */
    composer_button(&c, BTN_EDIT, 1, g_now);
    key(&c, 12);
    CHECK(strcmp(tok(&s, 0, 2)->text, "F4") == 0 && c.step == 2);
    composer_button(&c, BTN_EDIT, 0, g_now);
    key(&c, 14);
    CHECK(strcmp(tok(&s, 0, 2)->text, "G4") == 0 && c.step == 3);
    /* Cursor + knobs. */
    turn(&c, ENC_CURSOR, -3);
    CHECK(c.step == 0);
    turn(&c, ENC_K2, 2); /* length 1 -> 3: swallows rests, but step 1 holds a note */
    CHECK(toast_is(&c, "WOULD COVER NEXT NOTE"));
    turn(&c, ENC_CURSOR, 5);
    CHECK(c.step == 5);
    turn(&c, ENC_K2, 1);
    CHECK(toast_is(&c, "STEP IS NOT A NOTE"));
    turn(&c, ENC_K1, 1); /* knob on a rest creates the default note */
    CHECK(tok(&s, 0, 5)->kind == BAX_TOKEN_NOTE);
    turn(&c, ENC_K1, 2);
    CHECK(steps_midi_from(tok(&s, 0, 5)->semitone, tok(&s, 0, 5)->octave) == 62);
    turn(&c, ENC_K2, 3);
    CHECK(tok(&s, 0, 5)->duration == 4);
    press(&c, BTN_SELECT); /* SELECT clears the step */
    CHECK(tok(&s, 0, 5)->kind == BAX_TOKEN_REST && total_steps(&s, 0) == 16);
    turn(&c, ENC_PAGE, 1); /* a page on: the append position at the end of the pattern */
    CHECK(c.step == 16);
    turn(&c, ENC_PAGE, -1);
    CHECK(c.step == 0);
    /* K3 walks the patterns; past the last one it asks before creating one. */
    {
        size_t before = s.pattern_count; /* edit_new_song seeds one per channel */
        int i;
        for (i = 1; i < (int)before; i++) {
            turn(&c, ENC_K3, 1);
            CHECK(c.pat == i && c.step == 0);
        }
        CHECK(s.pattern_count == before && composer_modal(&c) == COMPOSER_MODAL_NONE);
        turn(&c, ENC_K3, 1); /* past the last: the dialog opens, nothing is created */
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NEW_PATTERN);
        CHECK(s.pattern_count == before && c.pat == (int)before - 1);
        turn(&c, ENC_K1, 3); /* a stray turn does not answer the dialog */
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NEW_PATTERN && s.pattern_count == before);
        press(&c, BTN_SELECT); /* yes: the pattern appears and becomes current */
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NONE);
        CHECK(s.pattern_count == before + 1 && c.pat == (int)before);
        CHECK(strcmp(s.patterns[before].name, "p5") == 0);
        CHECK(total_steps(&s, before) == 16);
        CHECK(toast_is(&c, "NEW PATTERN CREATED"));
        turn(&c, ENC_K3, 1); /* past the new last one again: ask again */
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NEW_PATTERN);
        press(&c, BTN_HOME); /* back out: nothing is created */
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NONE && s.pattern_count == before + 1);
        CHECK(toast_is(&c, "CANCELLED"));
        turn(&c, ENC_K3, -(int)before - 1); /* back to the first: clamp, no creation */
        CHECK(c.pat == 0 && s.pattern_count == before + 1);

        /* EDIT + K3 opens the rename dialog seeded with the pattern's name. */
        CHECK(song_contains(&s, "p1"));
        composer_button(&c, BTN_EDIT, 1, g_now);
        turn(&c, ENC_K3, 1);
        composer_button(&c, BTN_EDIT, 0, g_now);
        CHECK(composer_modal(&c) == COMPOSER_MODAL_RENAME);
        CHECK(strcmp(composer_modal_text(&c), "p1") == 0);
        CHECK(composer_modal_caret(&c) == 1);
        turn(&c, ENC_CURSOR, -1);           /* caret to the first character */
        CHECK(composer_modal_caret(&c) == 0);
        turn(&c, ENC_K3, 1);                /* 'p' -> 'Q' */
        CHECK(strcmp(composer_modal_text(&c), "Q1") == 0);
        turn(&c, ENC_K1, 1);                /* ... and back to 'P' */
        CHECK(strcmp(composer_modal_text(&c), "P1") == 0);
        turn(&c, ENC_CURSOR, 1);
        turn(&c, ENC_K3, 1);                /* '1' -> '2' */
        CHECK(strcmp(composer_modal_text(&c), "P2") == 0);
        press(&c, BTN_SELECT);
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NONE);
        CHECK(strcmp(s.patterns[0].name, "P2") == 0 && toast_is(&c, "PATTERN RENAMED"));
        /* Every reference followed the rename: the old name is gone. */
        CHECK(!song_contains(&s, "p1") && song_contains(&s, "P2"));
        /* Put the original name back for the tests that follow. */
        CHECK_ST(edit_pattern_rename(&s, 0, "p1"), EDIT_OK);
        CHECK(strcmp(s.sequences[0].items[0].pattern_name, "p1") == 0);
    }

    /* EDIT + K4 gives the note its own instrument switch (an `inst` token). */
    {
        turn(&c, ENC_CURSOR, -8); /* back to step 0 of pattern 2 */
        turn(&c, ENC_K3, -1);     /* pattern p1 */
        CHECK(c.pat == 0);
        turn(&c, ENC_CURSOR, 3);
        turn(&c, ENC_K1, 1); /* a note to hang the switch on */
        CHECK(composer_page(&c) == PG_PATTERN);
        composer_button(&c, BTN_EDIT, 1, g_now);
        turn(&c, ENC_K4, 1);
        composer_button(&c, BTN_EDIT, 0, g_now);
        CHECK(strcmp(edit_pattern_inst_at(&s.patterns[0], c.step), s.instruments[0].name) == 0);
        CHECK(song_contains(&s, "inst lead C4") || song_contains(&s, "inst lead "));
        composer_button(&c, BTN_EDIT, 1, g_now);
        turn(&c, ENC_K4, -1); /* back to the channel default */
        composer_button(&c, BTN_EDIT, 0, g_now);
        CHECK(edit_pattern_inst_at(&s.patterns[0], c.step)[0] == '\0');
        turn(&c, ENC_CURSOR, -8); /* leave the cursor where the next tests expect it */
        CHECK(c.step == 0);
    }

    /* A struck key always sounds: with no channel instrument it falls back to the
     * song's first instrument instead of refusing with "NO INSTRUMENT". */
    {
        bax_song_t bare;
        CHECK(parse_text("chip gameboy\nbpm 120\ninst lead type=pulse1 duty=50\n"
                         "inst bass type=wave volume=80\n"
                         "pat p = C4 . E4\nseq s = p\nchannel 1 => seq s\n", &bare));
        composer_t bc;
        composer_init(&bc, &bare);
        g_now = 2000;
        nav_goto(&bc.nav, SCREEN_PATTERN);
        CHECK(bc.pat == 0 && bc.channel == 0);
        CHECK(edit_channel_inst_index(&bare, 0) < 0); /* no `inst` on the channel */
        (void)composer_take_events(&bc);
        composer_note_key(&bc, 7, 1);
        CHECK(composer_take_events(&bc) & CEV_AUDITION_ON);
        CHECK(bc.audition_inst == 0 && bc.audition_midi == 60);
        composer_note_key(&bc, 7, 0);
        bax_song_free(&bare);
    }

    /* Structured song: CURSOR/PAGE move the grid (section/role) and K1-K4 edit
     * values (feature 013). */
    {
        bax_song_t ss;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst lead type=pulse1 duty=50\ninst arp type=pulse2 duty=25\n"
                         "inst bass type=wave volume=90\ninst kick type=noise gb:width=7\n"
                         "pat mel_a = C4 . E4 .\npat harm_a = E4 . . .\n"
                         "pat bass_a = C3 . . .\npat drum_a = kick . . .\n"
                         "section intro use mel_a harm_a bass_a drum_a\n"
                         "section verse use mel_a harm_a bass_a drum_a\n"
                         "form main = intro verse\n"
                         "channel auto form main inst=lead|arp|bass|kick\n", &ss));
        CHECK(ss.channel_auto_form && ss.section_count == 2 && ss.form_count == 1);
        composer_t sc;
        composer_init(&sc, &ss);
        g_now += 100;
        CHECK(composer_page(&sc) == PG_SONG);
        CHECK(edit_auto_form_inst_index(&ss, 0) == 0);

        /* PAGE = ROLE (vertical), clamped, and never "unused" here. */
        turn(&sc, ENC_PAGE, 1);
        CHECK(sc.role_cursor == 1);
        CHECK(!toast_is(&sc, "PAGE: UNUSED HERE"));
        turn(&sc, ENC_PAGE, 9);
        CHECK(sc.role_cursor == EDIT_ROLE_COUNT - 1);
        turn(&sc, ENC_PAGE, -9);
        CHECK(sc.role_cursor == 0);

        /* CURSOR = SECTION (horizontal) plus the trailing "+" stop: turning onto
           it never creates; SELECT there adds the section (feature 013). */
        CHECK(sc.sec_cursor == 0);
        turn(&sc, ENC_CURSOR, 1);
        CHECK(sc.sec_cursor == 1);
        turn(&sc, ENC_CURSOR, 1);
        CHECK(sc.sec_cursor == 2 && ss.forms[0].section_count == 2); /* on "+" */
        turn(&sc, ENC_CURSOR, 1);                                    /* clamped */
        CHECK(sc.sec_cursor == 2 && ss.forms[0].section_count == 2);
        sc.now = g_now;        /* `turn` does not advance the clock; toasts need it */
        turn(&sc, ENC_K1, 1); /* no tile to edit on "+" */
        CHECK(toast_is(&sc, "SELECT: ADD SECTION"));
        press(&sc, BTN_SELECT); /* SELECT asks first (feature 016) */
        CHECK(ss.section_count == 2 && composer_modal(&sc) == COMPOSER_MODAL_NEW_SECTION);
        press(&sc, BTN_HOME); /* HOME cancels: nothing is added */
        CHECK(ss.section_count == 2 && composer_modal(&sc) == COMPOSER_MODAL_NONE);
        press(&sc, BTN_SELECT);
        press(&sc, BTN_SELECT); /* SEL on the card confirms */
        CHECK(ss.section_count == 3 && ss.forms[0].section_count == 3);
        CHECK(sc.sec_cursor == 2);
        CHECK(composer_page(&sc) == PG_SONG); /* adding stays on the Song page */
        turn(&sc, ENC_CURSOR, -1);
        CHECK(sc.sec_cursor == 1);
        turn(&sc, ENC_CURSOR, -1);
        CHECK(sc.sec_cursor == 0);

        /* K2 = INSTRUMENT for the selected role's channel (was K4). */
        {
            int before = edit_auto_form_inst_index(&ss, 1);
            turn(&sc, ENC_PAGE, 1); /* role 2 (harm) */
            CHECK(sc.role_cursor == 1);
            turn(&sc, ENC_K2, 1); /* next instrument for that role */
            CHECK(edit_auto_form_inst_index(&ss, 1) == before + 1);
            turn(&sc, ENC_K2, -1);
            CHECK(edit_auto_form_inst_index(&ss, 1) == before);
        }

        /* K3 = TEMPO; K4 = FORM (a single-form song cannot move). */
        turn(&sc, ENC_K3, 1);
        CHECK(ss.bpm == 121);
        turn(&sc, ENC_K3, -1);
        CHECK(ss.bpm == 120);
        turn(&sc, ENC_K4, 1);
        CHECK(ss.steps_per_bar == 16); /* Steps/bar is not a Song knob (015) */
        CHECK(sc.form_cursor == 0);

        /* K1 = PATTERN: a plain turn moves only the tile cursor. */
        {
            int before_pat = sc.sec_pat;
            const bax_section_part_t *harm = test_role_part(&ss, "intro", "harm");
            turn(&sc, ENC_K1, 1);
            CHECK(sc.sec_pat != before_pat);
            CHECK(harm && strcmp(harm->patterns[0], "harm_a") == 0);
        }
        CHECK_ST(edit_auto_form_set_inst(&ss, 1, "nope"), EDIT_NOT_FOUND);
        CHECK_ST(edit_auto_form_set_inst(&ss, 1, ""), EDIT_RANGE);
        bax_song_free(&ss);
    }

    /* PLAY on the Pattern screen auditions that pattern alone. */
    {
        nav_goto(&c.nav, SCREEN_PATTERN);
        (void)composer_take_events(&c);
        CHECK(composer_pattern_solo(&c) == 0);
        press(&c, BTN_PLAY);
        CHECK(composer_take_events(&c) == CEV_PLAY_TOGGLE);
        CHECK(composer_pattern_solo(&c) == 1 && toast_is(&c, "PLAY: THIS PATTERN"));
        press(&c, BTN_PLAY);
        (void)composer_take_events(&c);
        CHECK(composer_pattern_solo(&c) == 0 && toast_is(&c, "PLAY: WHOLE SONG"));
        press(&c, BTN_PLAY); /* solo on again, then leave the page: whole song */
        (void)composer_take_events(&c);
        CHECK(composer_pattern_solo(&c) == 1);
        nav_goto(&c.nav, SCREEN_SONG);
        CHECK(composer_pattern_solo(&c) == 0);
        nav_goto(&c.nav, SCREEN_PATTERN);
    }

    /* Pattern effect via K4 and via the FX picker. */
    size_t vib;
    CHECK_ST(edit_effect_new(&s, BAX_EFFECT_VIBRATO, &vib), EDIT_OK);
    turn(&c, ENC_K4, 1);
    CHECK(strcmp(tok(&s, 0, 0)->effect_name, "vib1") == 0);
    turn(&c, ENC_K4, -1);
    CHECK(tok(&s, 0, 0)->effect_name[0] == '\0');
    press(&c, BTN_FX);
    CHECK(composer_page(&c) == PG_FX && c.fx_pick == 0);
    turn(&c, ENC_K1, 1);
    CHECK(c.fx_pick == 1);
    press(&c, BTN_SELECT);
    CHECK(strcmp(tok(&s, 0, 0)->effect_name, "vib1") == 0);
    CHECK(composer_page(&c) == PG_PATTERN); /* picking returns */

    /* HOME: back from a detail page, then from the screen. */
    press(&c, BTN_ARP);
    CHECK(composer_page(&c) == PG_ARP);
    press(&c, BTN_HOME);
    CHECK(composer_page(&c) == PG_PATTERN);
    press(&c, BTN_HOME);
    CHECK(composer_page(&c) == PG_SONG);
    press(&c, BTN_HOME);
    CHECK(toast_is(&c, "ALREADY AT SONG"));

    /* Hold HOME: help card appears, other controls are ignored, release does not back out. */
    press(&c, BTN_SEQ);
    CHECK(composer_page(&c) == PG_SEQUENCE);
    g_now += 100;
    composer_button(&c, BTN_HOME, 1, g_now);
    c.redraw = 0;
    composer_tick(&c, g_now + NAV_HELP_HOLD_MS - 1);
    CHECK(!c.nav.help);
    composer_tick(&c, g_now + NAV_HELP_HOLD_MS);
    CHECK(c.nav.help && (c.redraw & CW_ALL));
    (void)composer_take_events(&c); /* drop events from the earlier steps */
    press(&c, BTN_SEQ);
    turn(&c, ENC_K1, 5);
    composer_note_key(&c, 3, 1);
    CHECK(composer_page(&c) == PG_SEQUENCE);
    CHECK((composer_take_events(&c) & CEV_AUDITION_ON) == 0);
    composer_note_key(&c, 3, 0); /* release while help is open still stops the audition */
    CHECK((composer_take_events(&c) & CEV_AUDITION_OFF) != 0);
    g_now += NAV_HELP_HOLD_MS + 50;
    composer_button(&c, BTN_HOME, 0, g_now);
    CHECK(!c.nav.help && composer_page(&c) == PG_SEQUENCE);

    /* Sequence. */
    CHECK(composer_page(&c) == PG_SEQUENCE);
    press(&c, BTN_SELECT); /* SELECT asks which pattern (feature 016) */
    CHECK(composer_modal(&c) == COMPOSER_MODAL_PICK_PATTERN);
    press(&c, BTN_HOME); /* HOME cancels: nothing added */
    CHECK(s.sequences[0].item_count == 1 && composer_modal(&c) == COMPOSER_MODAL_NONE);
    press(&c, BTN_SELECT);
    CHECK(composer_modal(&c) == COMPOSER_MODAL_PICK_PATTERN);
    press(&c, BTN_SELECT); /* confirm the offered pattern */
    CHECK(s.sequences[0].item_count == 2 && c.tile == 1);
    CHECK(strcmp(s.sequences[0].items[1].pattern_name, "p2") == 0);
    turn(&c, ENC_K1, 1); /* tile pattern p2 -> p3 */
    CHECK(strcmp(s.sequences[0].items[1].pattern_name, "p3") == 0);
    turn(&c, ENC_K2, 1);
    CHECK(song_contains(&s, "seq s1 = p1 p3:oct(1)\n"));
    composer_button(&c, BTN_EDIT, 1, g_now);
    turn(&c, ENC_CURSOR, -1); /* EDIT + cursor moves the tile */
    composer_button(&c, BTN_EDIT, 0, g_now);
    CHECK(c.tile == 0 && song_contains(&s, "seq s1 = p3:oct(1) p1\n"));
    turn(&c, ENC_CURSOR, 1);
    composer_button(&c, BTN_EDIT, 1, g_now);
    press(&c, BTN_SELECT); /* EDIT + SELECT removes */
    composer_button(&c, BTN_EDIT, 0, g_now);
    CHECK(s.sequences[0].item_count == 1 && song_contains(&s, "seq s1 = p3:oct(1)\n"));
    turn(&c, ENC_K3, 1); /* bind channel 1 to the next sequence */
    CHECK(strcmp(s.channels[0].ref_names[0], "s2") == 0);
    turn(&c, ENC_K3, -1);
    CHECK(strcmp(s.channels[0].ref_names[0], "s1") == 0);
    turn(&c, ENC_PAGE, 1); /* PAGE moves down the channel lanes */
    CHECK(c.channel == 1 && c.pat == 1 && c.inst == 1);
    turn(&c, ENC_PAGE, -1);
    CHECK(c.channel == 0);

    /* Instrument screen and envelope page. */
    press(&c, BTN_SEQ);
    CHECK(composer_page(&c) == PG_PATTERN);
    press(&c, BTN_SEQ);
    CHECK(composer_page(&c) == PG_INSTRUMENT);
    turn(&c, ENC_K1, 1);
    CHECK(s.instruments[0].duty_x1000 == 75000);
    turn(&c, ENC_K2, -1);
    CHECK(s.instruments[0].env.level == 11); /* LEVEL = envelope start */
    turn(&c, ENC_K3, 5);
    CHECK(s.instruments[0].env.period == 6); /* PERIOD */
    turn(&c, ENC_K3, -1);
    CHECK(s.instruments[0].env.period == 5);
    press(&c, BTN_ENV);
    CHECK(composer_page(&c) == PG_ENV);
    turn(&c, ENC_K1, -2);
    CHECK(s.instruments[0].env.level == 9);
    turn(&c, ENC_K3, 2);
    CHECK(s.instruments[0].env.period == 7);
    turn(&c, ENC_CURSOR, 1);
    CHECK(toast_is(&c, "CURSOR: UNUSED HERE"));
    press(&c, BTN_SELECT);
    CHECK(c.env_sweep == 1);
    CHECK(toast_is(&c, "SWEEP"));
    press(&c, BTN_SELECT);
    CHECK(c.env_sweep == 0);
    CHECK(toast_is(&c, "ENVELOPE"));
    press(&c, BTN_HOME);
    CHECK(composer_page(&c) == PG_INSTRUMENT);

    /* Audition uses the instrument shown on instrument pages (CURSOR selects it). */
    turn(&c, ENC_CURSOR, 1);
    composer_take_events(&c);
    key(&c, 0);
    CHECK(c.audition_inst == 1);
    composer_take_events(&c);

    /* Wave drawing on a wave instrument. */
    c.channel = 0;
    nav_goto(&c.nav, SCREEN_SONG);
    turn(&c, ENC_K3, 2); /* channel 3: bass (wave) */
    CHECK(c.channel == 2 && c.inst == 2);
    press(&c, BTN_ENV);
    CHECK(composer_page(&c) == PG_ENV);
    turn(&c, ENC_CURSOR, 4);
    CHECK(c.wave_cursor == 4 && c.wave_scroll == 0);
    int before_sample = s.instruments[2].wave.samples[4];
    turn(&c, ENC_K1, -1);
    CHECK(s.instruments[2].wave.samples[4] == before_sample - 1);
    turn(&c, ENC_K3, 1); /* opens PICK WAVE */
    CHECK(composer_modal(&c) == COMPOSER_MODAL_PICK_WAVE);
    turn(&c, ENC_CURSOR, 4); /* highlight SAW (bank 4) */
    press(&c, BTN_SELECT);   /* choose -> confirm */
    CHECK(composer_modal(&c) == COMPOSER_MODAL_CONFIRM_WAVE);
    press(&c, BTN_SELECT);   /* replace */
    CHECK(s.instruments[2].wave.samples[7] == 3); /* SAW: i/2 */
    press(&c, BTN_SELECT);   /* WAVE LIST again */
    turn(&c, ENC_CURSOR, -2); /* highlighted SAW -> SQUARE (bank 2) */
    press(&c, BTN_SELECT);   /* choose */
    press(&c, BTN_SELECT);   /* replace */
    CHECK(s.instruments[2].wave.samples[7] == 0 && s.instruments[2].wave.samples[16] == 15);
    turn(&c, ENC_K2, -1);
    CHECK(s.instruments[2].wave_volume == 50);
    turn(&c, ENC_CURSOR, 16); /* walk to sample 20 (every sample is drawn) */
    CHECK(c.wave_cursor == 20 && c.wave_scroll == 0 && s.instruments[2].wave.samples[20] == 15);
    turn(&c, ENC_CURSOR, -16); /* sample 4 is low (0) again */
    turn(&c, ENC_FINE, 1);
    turn(&c, ENC_K1, 1); /* coarse sample step */
    CHECK(s.instruments[2].wave.samples[4] == 5);
    turn(&c, ENC_FINE, -1);
    press(&c, BTN_HOME);

    /* Vibrato and arpeggio pages create effects on demand. */
    press(&c, BTN_LFO);
    CHECK(composer_page(&c) == PG_LFO && c.vib_eff == 0);
    CHECK(edit_effect_count(&s, BAX_EFFECT_VIBRATO) == 1);
    turn(&c, ENC_K1, 1);
    CHECK(edit_vib_get(&s, (size_t)c.vib_eff, 0) == 4);
    turn(&c, ENC_K3, 1);
    CHECK(song_contains(&s, "effect vib1 = vib:4,6,square"));
    press(&c, BTN_SELECT);
    CHECK(edit_effect_count(&s, BAX_EFFECT_VIBRATO) == 2);
    CHECK(c.vib_eff == 1);
    turn(&c, ENC_K4, -1);
    CHECK(c.vib_eff == 0);
    press(&c, BTN_HOME);
    press(&c, BTN_ARP);
    CHECK(composer_page(&c) == PG_ARP && c.arp_eff < 0);
    turn(&c, ENC_K1, 1);
    CHECK(toast_is(&c, "NO ARPEGGIO: PRESS SELECT"));
    press(&c, BTN_SELECT);
    CHECK(c.arp_eff >= 0 && edit_arp_get(&s, (size_t)c.arp_eff, 0) == 4);
    turn(&c, ENC_K3, 7);
    CHECK(song_contains(&s, "effect arp1 = arp:4,7,7"));
    press(&c, BTN_HOME);

    /* The FX picker also lists NEW VIBRATO / ARPEGGIO / PORTAMENTO / BEND to create-and-apply. */
    CHECK(composer_fx_count(&s) == 8); /* NONE, vib1, vib2, arp1, + 4 NEW */
    CHECK(strcmp(composer_fx_name(&s, 4), "NEW VIBRATO") == 0);
    CHECK(strcmp(composer_fx_name(&s, 5), "NEW ARPEGGIO") == 0);
    CHECK(strcmp(composer_fx_name(&s, 6), "NEW PORTAMENTO") == 0);
    CHECK(strcmp(composer_fx_name(&s, 7), "NEW BEND") == 0);
    nav_goto(&c.nav, SCREEN_PATTERN);
    c.pat = 0;
    c.step = 0;
    press(&c, BTN_FX);
    c.fx_pick = 5; /* NEW ARPEGGIO */
    press(&c, BTN_SELECT);
    CHECK(strcmp(tok(&s, 0, 0)->effect_name, "arp2") == 0);
    CHECK(edit_effect_count(&s, BAX_EFFECT_ARPEGGIO) == 2);
    CHECK(composer_page(&c) == PG_PATTERN);

    /* Portamento and bend effects can also be created. */
    size_t pi, bi;
    CHECK_ST(edit_effect_new(&s, BAX_EFFECT_PORTAMENTO, &pi), EDIT_OK);
    CHECK_ST(edit_effect_new(&s, BAX_EFFECT_BEND, &bi), EDIT_OK);
    CHECK(strcmp(s.effects[pi].raw_expr, "port:96") == 0);
    CHECK(strcmp(s.effects[bi].raw_expr, "bend:+12,exp,0,1") == 0);

    /* Song-level (GLO) page: tempo, steps per bar, scale root/mode. */
    press(&c, BTN_GLO);
    CHECK(composer_page(&c) == PG_GLOBAL);
    turn(&c, ENC_K3, 3); /* root: no scale (-1) + 3 -> D */
    CHECK(song_contains(&s, "scale D major"));
    turn(&c, ENC_K4, 2); /* mode: major -> dorian */
    CHECK(song_contains(&s, "scale D dorian"));
    turn(&c, ENC_K3, -3); /* root back to OFF clears the scale */
    CHECK(song_lacks(&s, "scale "));
    turn(&c, ENC_K1, 5);
    CHECK(s.bpm == 136);
    turn(&c, ENC_K2, 8);
    CHECK(s.steps_per_bar == 16);
    press(&c, BTN_HOME);

    /* Mix: transient mute/solo and levels on the instrument's vol=. */
    nav_goto(&c.nav, SCREEN_MIX);
    c.channel = 0;
    composer_take_events(&c);
    press(&c, BTN_SELECT);
    CHECK(composer_audible_mask(&c) == 0x0E && (composer_take_events(&c) & CEV_MIX_CHANGED));
    composer_button(&c, BTN_EDIT, 1, g_now);
    turn(&c, ENC_CURSOR, 1);
    press(&c, BTN_SELECT); /* EDIT + SELECT: solo channel 2 */
    composer_button(&c, BTN_EDIT, 0, g_now);
    CHECK(composer_audible_mask(&c) == 0x02);
    turn(&c, ENC_K3, -1); /* solo off by knob */
    CHECK(composer_audible_mask(&c) == 0x0E);
    turn(&c, ENC_K2, -1); /* unmute channel 2 (not muted) stays audible */
    CHECK(composer_audible_mask(&c) == 0x0E);
    turn(&c, ENC_CURSOR, -1);
    turn(&c, ENC_K2, -1); /* unmute channel 1 */
    CHECK(composer_audible_mask(&c) == 0x0F);
    turn(&c, ENC_K1, -3);
    CHECK(s.instruments[0].env.level == 6); /* 9 - 3 on the envelope level */
    char *txt = write_text(&s);
    CHECK(!contains(txt, "mute") && !contains(txt, "solo")); /* never saved */
    bax_free(txt);

    CHECK(idempotent(&s, "controller session"));
    dump_song(&s, "controller_session");

    /* NEW SONG (SELECT on the GLO page, confirmed) replaces the model with a blank one. */
    press(&c, BTN_GLO);
    CHECK(composer_page(&c) == PG_GLOBAL);
    press(&c, BTN_SELECT);
    CHECK(toast_is(&c, "NEW SONG? PRESS SELECT AGAIN")); /* first press only arms */
    press(&c, BTN_SELECT);
    CHECK(composer_take_events(&c) & CEV_SONG_RESET);
    CHECK(s.instrument_count == 4 && composer_page(&c) == PG_SONG);
    bax_song_free(&s);
}

/* ------------------------------------------------------------------------ */
/* Compile after edit                                                        */
/* ------------------------------------------------------------------------ */

/* ------------------------------------------------------------------------ */
/* Grid and screens                                                          */
/* ------------------------------------------------------------------------ */

static void row_text(const grid_t *g, int row, char *buf) {
    for (int c = 0; c < GRID_COLS; c++) {
        uint8_t ch = g->cell[row][c].ch;
        buf[c] = ch >= 0x80 ? '#' : (char)ch;
    }
    buf[GRID_COLS] = '\0';
}

static int row_starts(const grid_t *g, int row, const char *prefix) {
    char buf[GRID_COLS + 1];
    row_text(g, row, buf);
    return strncmp(buf, prefix, strlen(prefix)) == 0;
}

static int row_has(const grid_t *g, int row, const char *needle) {
    char buf[GRID_COLS + 1];
    row_text(g, row, buf);
    return strstr(buf, needle) != NULL;
}

typedef struct {
    int runs;
    int cells;
    int max_run;
} flush_stats_t;

static void count_run(void *ctx, int col, int row, const grid_cell_t *cells, int n) {
    flush_stats_t *st = (flush_stats_t *)ctx;
    (void)col;
    (void)row;
    (void)cells;
    st->runs++;
    st->cells += n;
    if (n > st->max_run) st->max_run = n;
}

static void test_grid(void) {
    static grid_t g, shown;
    grid_clear(&g, GRID_ATTR(GC_WHITE, GC_BLACK));
    CHECK(g.cell[0][0].ch == ' ' && g.cell[GRID_ROWS - 1][GRID_COLS - 1].ch == ' ');

    /* Text folds to upper case and clips at the right edge; bad coordinates are ignored. */
    CHECK(grid_text(&g, 20, 3, "abcdefgh", GRID_ATTR(GC_CYAN, GC_BLACK)) == GRID_COLS);
    CHECK(g.cell[3][20].ch == 'A' && g.cell[3][23].ch == 'D');
    grid_put(&g, -1, 0, 'X', 0);
    grid_put(&g, GRID_COLS, 0, 'X', 0);
    grid_put(&g, 0, GRID_ROWS, 'X', 0);
    CHECK(g.cell[0][0].ch == ' ');
    /* A character the font cannot draw becomes '?', never a blank gap. */
    grid_put(&g, 0, 0, '|', 0);
    grid_put(&g, 1, 0, '[', 0);
    grid_put(&g, 2, 0, 0x01, 0);
    CHECK(g.cell[0][0].ch == '?' && g.cell[0][1].ch == '?' && g.cell[0][2].ch == '?');
    grid_put(&g, 0, 0, ' ', 0);
    grid_put(&g, 1, 0, ' ', 0);
    grid_put(&g, 2, 0, ' ', 0);

    grid_field(&g, 0, 1, 6, "abcdefghij", GRID_ATTR(GC_WHITE, GC_BLACK));
    CHECK(g.cell[1][5].ch == 'F' && g.cell[1][6].ch == ' ');
    grid_field(&g, 0, 1, 6, "ab", GRID_ATTR(GC_WHITE, GC_BLACK));
    CHECK(g.cell[1][1].ch == 'B' && g.cell[1][2].ch == ' ' && g.cell[1][5].ch == ' ');
    grid_field_right(&g, 0, 2, 5, "12", GRID_ATTR(GC_WHITE, GC_BLACK));
    CHECK(g.cell[2][3].ch == '1' && g.cell[2][4].ch == '2' && g.cell[2][0].ch == ' ');
    grid_int(&g, 0, 2, 5, -7, GRID_ATTR(GC_WHITE, GC_BLACK));
    CHECK(g.cell[2][3].ch == '-' && g.cell[2][4].ch == '7');

    /* Horizontal bar: whole and half cells, clamped. */
    grid_hbar(&g, 0, 4, 4, 5, 8, 1, 2); /* 5/8 of 4 cells = 2.5 -> two full + half */
    CHECK(g.cell[4][0].ch == GCH_FULL && g.cell[4][1].ch == GCH_FULL && g.cell[4][2].ch == GCH_LHALF &&
          g.cell[4][3].ch == GCH_SHADE);
    grid_hbar(&g, 0, 4, 4, 99, 8, 1, 2);
    CHECK(g.cell[4][3].ch == GCH_FULL);
    grid_hbar(&g, 0, 4, 4, -3, 8, 1, 2);
    CHECK(g.cell[4][0].ch == GCH_SHADE);

    /* Flush: first flush sends the differences, a second sends nothing. */
    memset(&shown, 0, sizeof(shown));
    flush_stats_t st = { 0, 0, 0 };
    int sent = grid_flush(&shown, &g, count_run, &st);
    CHECK(sent == st.cells && st.cells > 0);
    CHECK(grid_diff_count(&shown, &g) == 0);
    memset(&st, 0, sizeof(st));
    CHECK(grid_flush(&shown, &g, count_run, &st) == 0 && st.runs == 0);

    /* One changed cell is one run of one cell; two cells 2 apart bridge into one run. */
    g.cell[5][3].ch = 'Z';
    memset(&st, 0, sizeof(st));
    grid_flush(&shown, &g, count_run, &st);
    CHECK(st.runs == 1 && st.cells == 1);
    g.cell[6][3].ch = 'Z';
    g.cell[6][5].ch = 'Z';
    memset(&st, 0, sizeof(st));
    grid_flush(&shown, &g, count_run, &st);
    CHECK(st.runs == 1 && st.cells == 3);
    g.cell[7][1].ch = 'Z';
    g.cell[7][9].ch = 'Z';
    memset(&st, 0, sizeof(st));
    grid_flush(&shown, &g, count_run, &st);
    CHECK(st.runs == 2 && st.cells == 2);
    CHECK(st.max_run <= GRID_COLS);

    char snap[GRID_COLS * GRID_ROWS + GRID_ROWS + 1];
    grid_snapshot(&g, snap);
    CHECK(strlen(snap) == (size_t)(GRID_COLS * GRID_ROWS + GRID_ROWS));
}

/* Every character a screen emits must have a glyph, or it would show as a blank gap. */
static int undefined_glyphs(const grid_t *g) {
    int bad = 0;
    for (int r = 0; r < GRID_ROWS; r++) {
        for (int c = 0; c < GRID_COLS; c++) {
            if (!glyph_defined(g->cell[r][c].ch)) {
                printf("  undefined glyph 0x%02X '%c' at col %d row %d\n", g->cell[r][c].ch,
                       g->cell[r][c].ch >= 0x20 && g->cell[r][c].ch < 0x7F ? g->cell[r][c].ch : '?', c, r);
                bad++;
            }
        }
    }
    return bad;
}

static void render(const composer_t *c, grid_t *g) {
    screens_render(c, g, g_now);
    CHECK(undefined_glyphs(g) == 0);
}

static void test_glyphs(void) {
    int lit_a = 0, lit_space = 0;
    for (int py = 0; py < GRID_CELL_H; py++) {
        for (int px = 0; px < GRID_CELL_W; px++) {
            lit_a += glyph_pixel('A', px, py);
            lit_space += glyph_pixel(' ', px, py);
        }
    }
    CHECK(lit_a >= 10 && lit_space == 0);
    /* Text stays inside the 6x10 area centred in the cell, so neighbours never touch. */
    for (int ch = 0x20; ch <= 0x5F; ch++) {
        for (int py = 0; py < GRID_CELL_H; py++) {
            for (int px = 0; px < GRID_CELL_W; px++) {
                if (glyph_pixel((uint8_t)ch, px, py)) CHECK(px >= 2 && px < 8 && py >= 1 && py < 11);
            }
        }
    }
    /* Bars grow from the bottom: bar 8 fills the cell height, bar 1 only the lowest rows. */
    CHECK(glyph_pixel(GCH_BAR8, 4, 0) && glyph_pixel(GCH_BAR8, 4, 11));
    CHECK(!glyph_pixel(GCH_BAR1, 4, 0) && glyph_pixel(GCH_BAR1, 4, 11));
    int prev = 0;
    for (int b = GCH_BAR1; b <= GCH_BAR8; b++) {
        int n = 0;
        for (int py = 0; py < GRID_CELL_H; py++) n += glyph_pixel((uint8_t)b, 4, py);
        CHECK(n > prev);
        prev = n;
    }
    CHECK(glyph_pixel(GCH_FULL, 0, 0) && glyph_pixel(GCH_FULL, 9, 11));
    CHECK(glyph_pixel(GCH_LHALF, 0, 6) && !glyph_pixel(GCH_LHALF, 9, 6));
    CHECK(glyph_defined('A') && glyph_defined(' ') && glyph_defined(GCH_HOLD) && !glyph_defined(0x7F));
    for (int ch = 'A'; ch <= 'Z'; ch++) CHECK(glyph_defined((uint8_t)ch));
    for (int ch = '0'; ch <= '9'; ch++) CHECK(glyph_defined((uint8_t)ch));
}

/* Feature 013, US2/US3: the Song page's strip follows the song's shape, from the
 * one control table — including straight after the classic -> structured
 * conversion (the 012 `SEL` action). */
static void test_song_shape_labels(void) {
    static grid_t g;
    bax_song_t s;
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    composer_t c;
    composer_init(&c, &s);
    g_now = 5000;
    nav_init(&c.nav);
    CHECK(composer_page(&c) == PG_SONG);

    /* Classic: the 005 strip. */
    {
        static const char *const labels[4] = { "TEMPO", "STEPS/BAR", "CHANNEL", "INSTRUMENT" };
        render(&c, &g);
        for (int k = 0; k < 4; k++) {
            char got[GRID_COLS + 1];
            row_text(&g, SCREEN_KNOB_FIRST_ROW + k, got);
            CHECK(strncmp(got + 3, labels[k], strlen(labels[k])) == 0);
        }
    }

    /* Convert (what `SEL` does on a classic song): the strip switches to the
       builder map and the movement knobs stop being unused. */
    CHECK_ST(edit_song_make_sectional(&s), EDIT_OK);
    CHECK(s.form_count > 0 && s.section_count > 0 && s.channel_auto_form);
    composer_init(&c, &s);
    nav_init(&c.nav);
    CHECK(composer_page(&c) == PG_SONG);
    {
        static const char *const labels[4] = { "PATTERN", "INSTRUMENT", "TEMPO", "FORM" };
        render(&c, &g);
        for (int k = 0; k < 4; k++) {
            char got[GRID_COLS + 1];
            row_text(&g, SCREEN_KNOB_FIRST_ROW + k, got);
            CHECK(strncmp(got + 3, labels[k], strlen(labels[k])) == 0);
        }
    }

    /* The values must follow those labels (fixbrief RB5). A classic resolver
       would print the steps/bar under K2 and the channel instrument under K4. */
    {
        char val[24];
        char bpm[16];
        const bax_form_t *f = (c.form_cursor >= 0) ? &s.forms[c.form_cursor] : NULL;
        snprintf(bpm, sizeof(bpm), "%d", s.bpm);
        screens_knob_value(&c, 2, val, sizeof(val));
        CHECK(strcmp(val, bpm) == 0);
        screens_knob_value(&c, 3, val, sizeof(val));
        CHECK(f != NULL && strcmp(val, f->name) == 0);
        screens_knob_value(&c, 0, val, sizeof(val));
        {
            const bax_section_t *sec = (f && c.sec_cursor >= 0 &&
                                        (size_t)c.sec_cursor < f->section_count)
                ? bax_song_find_section(&s, f->section_names[c.sec_cursor]) : NULL;
            int tile_ok = (sec == NULL) || strcmp(val, "NEW") == 0 || strcmp(val, "-") == 0 ||
                          val[0] == '('; /* the tile count when no tile is selected */
            for (int i = 0; sec && i < BAX_MAX_CHANNELS && !tile_ok; i++) {
                const bax_section_part_t *part = &sec->parts[i];
                if (c.sec_pat >= 0 && (size_t)c.sec_pat < part->pattern_count &&
                    strcmp(val, part->patterns[c.sec_pat]) == 0)
                    tile_ok = 1;
            }
            CHECK(tile_ok);
            CHECK(strcmp(val, bpm) != 0); /* never the classic tempo value */
        }
    }

    /* The help card of that shape says which knob moves the grid. CURSOR/PAGE
       sit past the buttons, so scan every card of the card cycle. */
    c.nav.help = 1;
    {
        int seen = 0;
        int cards = help_card_count(&c);
        CHECK(cards >= 1);
        for (int card = 0; card < cards; card++) {
            c.nav.home_down_at = g_now - (uint32_t)card * HELP_CARD_PAGE_MS;
            render(&c, &g);
            for (int r = 1; r <= HELP_LINES_PER_CARD; r++) {
                char row[GRID_COLS + 1], next[GRID_COLS + 1];
                row_text(&g, r, row);
                for (int i = GRID_COLS - 1; i >= 0 && row[i] == ' '; i--) row[i] = '\0';
                if (strcmp(row, "PAGE") != 0 && strcmp(row, "CURSOR") != 0) continue;
                row_text(&g, r + 1, next);
                for (int i = GRID_COLS - 1; i >= 0 && next[i] == ' '; i--) next[i] = '\0';
                if (strcmp(row, "PAGE") == 0) CHECK(strcmp(next + 1, "ROLE") == 0);
                else CHECK(strcmp(next + 1, "SECTION") == 0);
                seen++;
            }
        }
        CHECK(seen == 2);
    }
    c.nav.help = 0;
    bax_song_free(&s);
}

/* Every cell's character, without the attributes: two renders that differ only
 * in which cells are highlighted compare equal here. */
static void grid_chars(const grid_t *g, char *out) {
    int n = 0;
    for (int r = 0; r < GRID_ROWS; r++) {
        for (int col = 0; col < GRID_COLS; col++) out[n++] = (char)g->cell[r][col].ch;
    }
    out[n] = '\0';
}

/* FixBrief findings on PR #33 (fixbrief RB1 / RB3 / RB2). */
static void test_review_fixes(void) {
    /* RB3: a pick that cannot be inserted must not leave a new pattern behind. */
    {
        bax_song_t s;
        composer_t c;
        size_t before;
        bax_song_init(&s);
        CHECK_ST(edit_new_song(&s), EDIT_OK);
        CHECK_ST(edit_song_make_sectional(&s), EDIT_OK);
        composer_init(&c, &s);
        g_now += 100;
        nav_init(&c.nav);
        nav_goto(&c.nav, SCREEN_SEQUENCE);
        CHECK(composer_page(&c) == PG_SEQUENCE);
        press(&c, BTN_SELECT);
        CHECK(composer_modal(&c) == COMPOSER_MODAL_PICK_PATTERN);
        turn(&c, ENC_CURSOR, 9); /* the caret clamps onto NEW */
        before = s.pattern_count;
        c.form_cursor = -1; /* the builder has no section left to insert into */
        press(&c, BTN_SELECT);
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NONE);
        CHECK(s.pattern_count == before); /* the rejected pick added nothing */
        CHECK(toast_is(&c, "NO SECTION"));
        bax_song_free(&s);
    }

    /* RB1: a name that cannot be written inside `inst(...)` is refused before any
       reference is rewritten, so the pattern keeps its working token. */
    {
        bax_song_t s;
        char longname[BAX_MAX_NAME_LEN];
        memset(longname, 'A', 60);
        longname[60] = '\0';
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst lead type=pulse1 duty=50\n"
                         "pat p1 = inst(lead) C4 . . .\n"
                         "seq s1 = p1\n"
                         "channel 1 => inst lead seq s1\n", &s));
        CHECK(song_contains(&s, "inst(lead)"));
        CHECK_ST(edit_inst_rename(&s, 0, longname), EDIT_NAME_LONG);
        CHECK(song_contains(&s, "inst(lead)"));
        CHECK(strcmp(s.instruments[0].name, "lead") == 0);
        /* A name that still fits is accepted. */
        CHECK_ST(edit_inst_rename(&s, 0, "lead_alt"), EDIT_OK);
        CHECK(song_contains(&s, "inst(lead_alt)"));
        bax_song_free(&s);
    }

    /* RB2: the grid wave preview follows the cursor's 16-sample block on the
       Instrument page too, so K1 never edits a sample that is not drawn. */
    {
        bax_song_t s;
        composer_t c;
        static grid_t ga, gb;
        static char ca[GRID_ROWS * GRID_COLS + 1];
        static char cb[GRID_ROWS * GRID_COLS + 1];
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst w0 type=wave\n"
                         "pat p1 = C4 . . .\n"
                         "seq s1 = p1\n"
                         "channel 1 => inst w0 seq s1\n", &s));
        s.instruments[0].wave.count = 32;
        for (int i = 0; i < 16; i++) s.instruments[0].wave.samples[i] = 0;
        for (int i = 16; i < 32; i++) s.instruments[0].wave.samples[i] = 15;
        composer_init(&c, &s);
        g_now += 100;
        nav_goto(&c.nav, SCREEN_INSTRUMENT);
        CHECK(composer_page(&c) == PG_INSTRUMENT);
        c.wave_cursor = 0;
        render(&c, &ga);
        grid_chars(&ga, ca);
        c.wave_cursor = 16;
        render(&c, &gb);
        grid_chars(&gb, cb);
        CHECK(strcmp(ca, cb) != 0); /* samples 0-15 and 16-31 differ */
        bax_song_free(&s);
    }
}

/* Feature 014: PAGE pages the instrument list and the wave editor's window. */
static void test_page_knob(void) {
    /* Ten instruments: one click jumps 8; both ends clamp. */
    {
        char src[1600];
        size_t n = 0;
        bax_song_t s;
        composer_t c;
        n += (size_t)snprintf(src + n, sizeof(src) - n, "chip gameboy\nbpm 120\n");
        for (int i = 0; i < 10; i++) {
            n += (size_t)snprintf(src + n, sizeof(src) - n,
                                  "inst i%d type=pulse1 duty=50\n", i);
        }
        snprintf(src + n, sizeof(src) - n, "pat p1 = C4 . . .\nseq s1 = p1\n"
                                           "channel 1 => inst i0 seq s1\n");
        CHECK(parse_text(src, &s));
        CHECK(s.instrument_count == 10);
        composer_init(&c, &s);
        g_now += 100;
        nav_goto(&c.nav, SCREEN_INSTRUMENT);
        CHECK(composer_page(&c) == PG_INSTRUMENT);
        CHECK(c.inst == 0);
        turn(&c, ENC_PAGE, 1);
        CHECK(c.inst == 8);
        turn(&c, ENC_PAGE, 1); /* 16 -> clamped to the last instrument */
        CHECK(c.inst == 9);
        turn(&c, ENC_PAGE, -1);
        CHECK(c.inst == 1);
        /* The header shows the PAGE block, so a jump of 8 is visible (015). */
        {
            static grid_t g;
            c.inst = 8;
            render(&c, &g);
            CHECK(row_has(&g, 1, "9/10 P2/2"));
        }
        bax_song_free(&s);
    }

    /* A short list clamps too, and PAGE is not "unused" there. */
    {
        bax_song_t d;
        bax_song_init(&d);
        CHECK_ST(edit_new_song(&d), EDIT_OK);
        composer_t c;
        composer_init(&c, &d);
        g_now += 100;
        nav_goto(&c.nav, SCREEN_INSTRUMENT);
        c.now = g_now;
        turn(&c, ENC_PAGE, 1);
        CHECK(c.inst == (int)d.instrument_count - 1);
        CHECK(!toast_is(&c, "PAGE: UNUSED HERE"));
        turn(&c, ENC_PAGE, -1);
        CHECK(c.inst == 0);
        bax_song_free(&d);
    }

    /* Wave editor: a page is the drawn 16-sample window. */
    {
        bax_song_t w;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst wav type=wave volume=75 "
                         "wave=[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,"
                         "15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0]\n"
                         "pat p1 = C4 . . .\nseq s1 = p1\n"
                         "channel 1 => inst wav seq s1\n", &w));
        composer_t c;
        composer_init(&c, &w);
        g_now += 100;
        press(&c, BTN_ENV);
        CHECK(composer_page(&c) == PG_ENV);
        CHECK(c.wave_cursor == 0 && c.wave_scroll == 0);
        turn(&c, ENC_PAGE, 1);
        CHECK(c.wave_cursor == 16 && c.wave_scroll == 0); /* 32 samples, all drawn */
        turn(&c, ENC_PAGE, 1); /* clamped at the last sample */
        CHECK(c.wave_cursor == 31 && c.wave_scroll == 0);
        turn(&c, ENC_PAGE, -1);
        CHECK(c.wave_cursor == 15 && c.wave_scroll == 0);
        turn(&c, ENC_PAGE, -1);
        CHECK(c.wave_cursor == 0 && c.wave_scroll == 0);

        /* Wave Instrument page: K1 edits the sample under the cursor,
           EDIT+CURSOR moves that cursor, K2 is the wave volume, K3 opens the
           preset picker and K4 is length; bare CURSOR/PAGE stay the list. */
        nav_goto(&c.nav, SCREEN_INSTRUMENT);
        CHECK(composer_page(&c) == PG_INSTRUMENT);
        CHECK(edit_wave_preset_match(&w, 0) == -1); /* hand-drawn test wave */
        CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 0, ctx_for(BAX_VOICE_WAVE, 0)), "SAMPLE") == 0);
        CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 1, ctx_for(BAX_VOICE_WAVE, 0)), "WAVE VOL") == 0);
        CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 2, ctx_for(BAX_VOICE_WAVE, 0)), "PRESET") == 0);
        CHECK(strcmp(ctl_knob_label(PG_INSTRUMENT, 3, ctx_for(BAX_VOICE_WAVE, 0)), "UNUSED HERE") == 0);
        {
            int inst_before = c.inst;
            int sample0 = edit_inst_get(&w, 0, IP_WAVE_SAMPLE, 0);
            c.wave_cursor = 0;
            turn(&c, ENC_CURSOR, 1); /* past the last instrument: asks to add one */
            CHECK(composer_modal(&c) == COMPOSER_MODAL_NEW_INSTRUMENT);
            press(&c, BTN_HOME);
            CHECK(composer_modal(&c) == COMPOSER_MODAL_NONE);
            CHECK(c.inst == inst_before);
            turn(&c, ENC_PAGE, 1); /* PAGE stays 8 instruments */
            CHECK(c.inst == inst_before);
            turn(&c, ENC_K1, 1); /* K1 = sample under the cursor */
            CHECK(edit_inst_get(&w, 0, IP_WAVE_SAMPLE, 0) == sample0 + 1);
            composer_button(&c, BTN_EDIT, 1, g_now);
            turn(&c, ENC_CURSOR, 1); /* EDIT+CURSOR moves the sample cursor */
            composer_button(&c, BTN_EDIT, 0, g_now);
            CHECK(c.wave_cursor == 1);
            turn(&c, ENC_K1, 1);
            CHECK(edit_inst_get(&w, 0, IP_WAVE_SAMPLE, 1) == 2);
            turn(&c, ENC_K2, -1); /* K2 = wave volume (75 -> 50) */
            CHECK(w.instruments[0].wave_volume == 50);
            turn(&c, ENC_K3, 1); /* K3 opens PICK WAVE */
            CHECK(composer_modal(&c) == COMPOSER_MODAL_PICK_WAVE);
            turn(&c, ENC_CURSOR, 5); /* caret 0 (custom) -> TRIANGLE (bank 5) */
            press(&c, BTN_SELECT);   /* choose -> replace confirmation */
            CHECK(composer_modal(&c) == COMPOSER_MODAL_CONFIRM_WAVE);
            press(&c, BTN_SELECT);   /* replace */
            CHECK(edit_wave_preset_match(&w, 0) == 5);
            CHECK(w.instruments[0].wave.count == 32);
            CHECK(w.instruments[0].wave.samples[7] == (int)edit_wave_preset_sample(5, 7));
            /* Choosing the same preset again asks nothing. */
            turn(&c, ENC_K3, 1);
            CHECK(composer_modal(&c) == COMPOSER_MODAL_PICK_WAVE);
            press(&c, BTN_SELECT);
            CHECK(composer_modal(&c) == COMPOSER_MODAL_NONE);
            /* Cancel keeps the current wave. */
            turn(&c, ENC_K3, 1);
            turn(&c, ENC_CURSOR, 1); /* PULSE 25 */
            press(&c, BTN_HOME);
            CHECK(composer_modal(&c) == COMPOSER_MODAL_NONE);
            CHECK(edit_wave_preset_match(&w, 0) == 5);
            {
                static grid_t g;
                render(&c, &g);
                CHECK(row_has(&g, 9, "WAVE 32")); /* preview: no sample-block header */
                CHECK(!row_has(&g, 9, "("));      /* ... and no cursor block */
            }
        }
        bax_song_free(&w);
    }

    /* A wave voice is not special on the Instrument page: CURSOR/PAGE select
       instruments, so the movement encoders never switch jobs (feature 016). */
    {
        bax_song_t m;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst w type=wave volume=50 wave=[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15]\n"
                         "inst p type=pulse1 duty=50\n"
                         "inst n type=noise gb:width=15\n"
                         "pat p1 = C4 . . .\nseq s1 = p1\n"
                         "channel 1 => inst w seq s1\n", &m));
        composer_t c;
        composer_init(&c, &m);
        g_now += 100;
        nav_goto(&c.nav, SCREEN_INSTRUMENT);
        CHECK(c.inst == 0);
        turn(&c, ENC_CURSOR, 1);
        CHECK(c.inst == 1);
        turn(&c, ENC_CURSOR, -1);
        CHECK(c.inst == 0);
        turn(&c, ENC_PAGE, 1); /* 8 clamps to the last of 3 */
        CHECK(c.inst == 2);
        bax_song_free(&m);
    }

    /* A 16-sample wave walks to its own last sample, not to 31 (feature 015). */
    {
        bax_song_t q;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst short type=wave volume=75 "
                         "wave=[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15]\n"
                         "pat p1 = C4 . . .\nseq s1 = p1\n"
                         "channel 1 => inst short seq s1\n", &q));
        CHECK(q.instrument_count == 1 && q.instruments[0].wave.count == 16);
        CHECK(edit_wave_preset_match(&q, 0) == -1); /* a 16-sample ramp is custom */
        composer_t c;
        composer_init(&c, &q);
        g_now += 100;
        press(&c, BTN_ENV);
        CHECK(composer_page(&c) == PG_ENV);
        turn(&c, ENC_PAGE, 1);
        CHECK(c.wave_cursor == 15);
        turn(&c, ENC_PAGE, 1); /* clamped at the last sample */
        CHECK(c.wave_cursor == 15);
        turn(&c, ENC_PAGE, -1);
        CHECK(c.wave_cursor == 0);
        bax_song_free(&q);
    }

    /* Pulse 1 sweep lives on the ENV page: SEL toggles ENVELOPE <-> SWEEP. */
    {
        bax_song_t sw;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst lead type=pulse1 duty=50\n"
                         "inst harm type=pulse2 duty=25\n"
                         "pat p1 = C4 . . .\nseq s1 = p1\n"
                         "channel 1 => inst lead seq s1\n", &sw));
        composer_t c;
        composer_init(&c, &sw);
        g_now += 100;
        nav_goto(&c.nav, SCREEN_INSTRUMENT);
        press(&c, BTN_ENV);
        CHECK(composer_page(&c) == PG_ENV && c.env_sweep == 0);
        press(&c, BTN_SELECT); /* SWEEP view */
        CHECK(composer_page(&c) == PG_ENV && c.env_sweep == 1);
        turn(&c, ENC_K1, 2); /* time 2 */
        turn(&c, ENC_K2, 2); /* OFF -> UP -> DOWN */
        turn(&c, ENC_K3, 3); /* shift 3 */
        CHECK(edit_inst_get(&sw, 0, IP_SWEEP_PRESENT, 0) == 1);
        CHECK(edit_inst_get(&sw, 0, IP_SWEEP_TIME, 0) == 2);
        CHECK(edit_inst_get(&sw, 0, IP_SWEEP_DIR, 0) == (int)BAX_SWEEP_DIR_DOWN);
        CHECK(edit_inst_get(&sw, 0, IP_SWEEP_SHIFT, 0) == 3);
        CHECK(song_contains(&sw, "sweep={\"time\":2,\"direction\":\"down\",\"shift\":3}"));
        {
            char sv[16];
            screens_knob_value(&c, 1, sv, sizeof(sv));
            CHECK(strcmp(sv, "DOWN") == 0);
            screens_knob_value(&c, 0, sv, sizeof(sv));
            CHECK(strcmp(sv, "2") == 0);
        }
        press(&c, BTN_SELECT); /* back to the envelope view */
        CHECK(c.env_sweep == 0);
        press(&c, BTN_HOME); /* Instrument */
        CHECK(composer_page(&c) == SCREEN_INSTRUMENT);
        turn(&c, ENC_CURSOR, 1); /* pulse 2 */
        CHECK(c.inst == 1);
        press(&c, BTN_ENV);
        CHECK(composer_page(&c) == PG_ENV && c.env_sweep == 0);
        press(&c, BTN_SELECT); /* DONE (BACK) on pulse 2 */
        CHECK(composer_page(&c) == SCREEN_INSTRUMENT);
        c.now = g_now;
        turn(&c, ENC_K4, 1); /* K4 is unused on Pulse 2 */
        CHECK(toast_is(&c, "K4: UNUSED HERE"));
        bax_song_free(&sw);
    }

    /* New instrument: CURSOR past the last (or EDIT+SELECT) asks first. */
    {
        bax_song_t ni;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst lead type=pulse1 duty=50\n"
                         "pat p1 = C4 . . .\nseq s1 = p1\n"
                         "channel 1 => inst lead seq s1\n", &ni));
        composer_t c;
        composer_init(&c, &ni);
        g_now += 100;
        nav_goto(&c.nav, SCREEN_INSTRUMENT);
        CHECK(ni.instrument_count == 1);
        turn(&c, ENC_CURSOR, 1);
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NEW_INSTRUMENT);
        press(&c, BTN_HOME);
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NONE && ni.instrument_count == 1);
        turn(&c, ENC_CURSOR, 1);
        press(&c, BTN_SELECT);
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NONE);
        CHECK(ni.instrument_count == 2 && c.inst == 1);
        CHECK(ni.instruments[1].type == BAX_VOICE_PULSE1);
        CHECK(ni.instruments[1].duty_x1000 == 50000);
        CHECK(strcmp(ni.instruments[1].name, "INST1") == 0);
        composer_button(&c, BTN_EDIT, 1, g_now);
        press(&c, BTN_SELECT); /* EDIT+SELECT opens the prompt */
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NEW_INSTRUMENT);
        press(&c, BTN_SELECT); /* confirm */
        composer_button(&c, BTN_EDIT, 0, g_now);
        CHECK(ni.instrument_count == 3 && c.inst == 2);
        CHECK(strcmp(ni.instruments[2].name, "INST2") == 0);
        CHECK(composer_page(&c) == PG_INSTRUMENT);
        turn(&c, ENC_PAGE, 1); /* PAGE clamps, never asks */
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NONE);

        /* The NEW INSTRUMENT card lets the picker choose a voice type. */
        composer_button(&c, BTN_EDIT, 1, g_now);
        press(&c, BTN_SELECT); /* EDIT+SELECT opens the picker */
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NEW_INSTRUMENT);
        turn(&c, ENC_K2, 2); /* CURSOR/K1/K2/PAGE all pick: WAVE is index 2 */
        press(&c, BTN_SELECT); /* create a WAVE instrument */
        composer_button(&c, BTN_EDIT, 0, g_now);
        CHECK(ni.instrument_count == 4 && c.inst == 3);
        CHECK(ni.instruments[3].type == BAX_VOICE_WAVE && ni.instruments[3].wave.count == 32);
        CHECK(strcmp(ni.instruments[3].name, "INST3") == 0);

        /* EDIT+K4 deletes a referenced-free instrument after a confirm. */
        composer_button(&c, BTN_EDIT, 1, g_now);
        turn(&c, ENC_K4, 1);
        CHECK(composer_modal(&c) == COMPOSER_MODAL_DELETE_INSTRUMENT);
        press(&c, BTN_SELECT);
        composer_button(&c, BTN_EDIT, 0, g_now);
        CHECK(ni.instrument_count == 3);
        bax_song_free(&ni);
    }

    /* Sequence: PAGE goes down the lanes (was the same axis as CURSOR), and K4
       has no job there any more (feature 015). */
    {
        bax_song_t q;
        composer_t c;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst lead type=pulse1 duty=50\n"
                         "pat p1 = C4 . . .\npat p2 = D4 . . .\n"
                         "seq s1 = p1 p2\n"
                         "channel 1 => inst lead seq s1\n", &q));
        composer_init(&c, &q);
        g_now += 100;
        nav_goto(&c.nav, SCREEN_SEQUENCE);
        CHECK(composer_page(&c) == PG_SEQUENCE);
        CHECK(c.channel == 0);
        turn(&c, ENC_PAGE, 1);
        CHECK(c.channel == 1);
        turn(&c, ENC_PAGE, -1);
        CHECK(c.channel == 0);
        c.now = g_now;
        turn(&c, ENC_K4, 1);
        CHECK(toast_is(&c, "K4: UNUSED HERE"));
        CHECK(c.channel == 0);
        bax_song_free(&q);
    }

    /* Sequence on a structured song: a section role part carries no per-tile
       octave and is not bound to a sequence, so K2/K3 must say `UNUSED HERE`
       instead of the classic `OCTAVE` / `BIND SEQ` (feature 015) — and no knob
       may show a value it refuses to edit. */
    {
        bax_song_t q;
        composer_t c;
        static grid_t g;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst lead type=pulse1 duty=50\n"
                         "pat a = C4 . . .\npat b = E4 . . .\n"
                         "section theme {\n  mel = a b\n  harm = a\n  bass = a\n  perc = a\n}\n"
                         "form f1 = theme\n"
                         "channel auto form f1 inst=lead|lead|lead|lead\n", &q));
        composer_init(&c, &q);
        g_now += 100;
        nav_goto(&c.nav, SCREEN_SEQUENCE);
        CHECK(composer_page(&c) == PG_SEQUENCE);

        /* The strip: K1 keeps its job, K2-K4 read `UNUSED HERE` and show nothing. */
        render(&c, &g);
        for (int k = 1; k < 4; k++) {
            char row[GRID_COLS + 1];
            row_text(&g, SCREEN_KNOB_FIRST_ROW + k, row);
            CHECK(strncmp(row + 3, "UNUSED HERE", 11) == 0);
            char val[24];
            screens_knob_value(&c, k, val, sizeof(val));
            CHECK(val[0] == '\0');
        }
        {
            char row[GRID_COLS + 1], val[24];
            row_text(&g, SCREEN_KNOB_FIRST_ROW, row);
            CHECK(strncmp(row + 3, "PATTERN", 7) == 0);
            screens_knob_value(&c, 0, val, sizeof(val));
            CHECK(strcmp(val, "a") == 0); /* the selected tile's pattern */
        }

        /* Turning them reports the unused response, exactly as the strip says. */
        c.now = g_now;
        turn(&c, ENC_K2, 1);
        CHECK(toast_is(&c, "K2: UNUSED HERE"));
        turn(&c, ENC_K3, 1);
        CHECK(toast_is(&c, "K3: UNUSED HERE"));

        /* The classic song keeps its map: OCTAVE and BIND SEQ still edit. */
        {
            ctl_job_t j = ctl_job(PG_SEQUENCE, (ctl_control_t){ CTL_ENCODER, ENC_K2 },
                                  ctx_for(BAX_VOICE_PULSE1, 1));
            CHECK(j.unused);
            CHECK(strcmp(j.label, "UNUSED HERE") == 0);
            j = ctl_job(PG_SEQUENCE, (ctl_control_t){ CTL_ENCODER, ENC_K2 },
                        ctx_for(BAX_VOICE_PULSE1, 0));
            CHECK(!j.unused && strcmp(j.label, "OCTAVE") == 0);
            j = ctl_job(PG_SEQUENCE, (ctl_control_t){ CTL_ENCODER, ENC_K3 },
                        ctx_for(BAX_VOICE_PULSE1, 0));
            CHECK(!j.unused && strcmp(j.label, "BIND SEQ") == 0);
        }
        bax_song_free(&q);
    }

    /* Song builder: K4 switches the form (no more Steps/bar here). */
    {
        bax_song_t f;
        composer_t c;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst lead type=pulse1 duty=50\n"
                         "pat a = C4 . . .\npat b = E4 . . .\n"
                         "section s1 use a . . .\nsection s2 use b . . .\n"
                         "form f1 = s1\nform f2 = s2\n"
                         "channel auto form f1 inst=lead|lead|lead|lead\n", &f));
        CHECK(f.form_count == 2);
        composer_init(&c, &f);
        g_now += 100;
        CHECK(composer_page(&c) == PG_SONG);
        CHECK(c.form_cursor == 0);
        turn(&c, ENC_K4, 1);
        CHECK(c.form_cursor == 1);
        CHECK(strcmp(f.forms[c.form_cursor].name, "f2") == 0);
        turn(&c, ENC_K4, 1); /* clamped at the last form */
        CHECK(c.form_cursor == 1);
        turn(&c, ENC_K4, -1);
        CHECK(c.form_cursor == 0);
        bax_song_free(&f);
    }

    /* A 16-sample wave is drawn as 16; on the ENV editor PAGE stops at 15. */
    {
        bax_song_t w16;
        composer_t c;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst w16 type=wave volume=50 "
                         "wave=[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15]\n"
                         "pat p1 = C4 . . .\nseq s1 = p1\n"
                         "channel 1 => inst w16 seq s1\n", &w16));
        composer_init(&c, &w16);
        g_now += 100;
        press(&c, BTN_ENV);
        CHECK(composer_page(&c) == PG_ENV);
        turn(&c, ENC_PAGE, 1);
        CHECK(c.wave_cursor == 15); /* 16 samples: clamped */
        bax_song_free(&w16);
    }

    /* Mix K1 changes a wave channel's level (it IS the wave volume). */
    {
        bax_song_t m;
        composer_t c;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst bass type=wave volume=50 "
                         "wave=[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,"
                         "15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0]\n"
                         "pat p1 = C4 . . .\nseq s1 = p1\n"
                         "channel 1 => inst bass seq s1\n", &m));
        composer_init(&c, &m);
        g_now += 100;
        nav_goto(&c.nav, SCREEN_MIX);
        CHECK(composer_page(&c) == PG_MIX);
        {
            int before = (int)m.instruments[0].wave_volume;
            turn(&c, ENC_K1, 1);
            CHECK((int)m.instruments[0].wave_volume != before);
            turn(&c, ENC_K1, -1);
            CHECK((int)m.instruments[0].wave_volume == before);
        }
        bax_song_free(&m);
    }

    /* EDIT + the section knob renames the section and every form reference. */
    {
        bax_song_t r;
        composer_t c;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst lead type=pulse1 duty=50\n"
                         "pat a = C4 . . .\npat b = E4 . . .\n"
                         "section one use a . . .\nsection two use b . . .\n"
                         "form f1 = one two\n"
                         "channel auto form f1 inst=lead|lead|lead|lead\n", &r));
        composer_init(&c, &r);
        g_now += 100;
        CHECK(composer_page(&c) == PG_SONG && c.sec_cursor == 0);
        composer_button(&c, BTN_EDIT, 1, g_now);
        turn(&c, ENC_CURSOR, 1); /* EDIT + CURSOR: rename the section */
        composer_button(&c, BTN_EDIT, 0, g_now);
        CHECK(composer_modal(&c) == COMPOSER_MODAL_RENAME && c.rename_section == 1);
        snprintf(c.modal_name, sizeof(c.modal_name), "intro");
        press(&c, BTN_SELECT);
        CHECK(composer_modal(&c) == COMPOSER_MODAL_NONE);
        CHECK(strcmp(r.sections[0].name, "intro") == 0);
        CHECK(strcmp(r.forms[0].section_names[0], "intro") == 0);
        CHECK(strcmp(r.forms[0].section_names[1], "two") == 0);
        /* A taken name is refused and the dialog stays open. */
        composer_button(&c, BTN_EDIT, 1, g_now);
        turn(&c, ENC_CURSOR, 1);
        composer_button(&c, BTN_EDIT, 0, g_now);
        snprintf(c.modal_name, sizeof(c.modal_name), "two");
        press(&c, BTN_SELECT);
        CHECK(composer_modal(&c) == COMPOSER_MODAL_RENAME);
        CHECK(toast_is(&c, "NAME ALREADY IN USE"));
        bax_song_free(&r);
    }

    /* A pulse envelope page has no wave to page: named reason, no movement. */
    {
        bax_song_t p;
        CHECK(parse_text("chip gameboy\nbpm 120\n"
                         "inst pul type=pulse1 duty=50\n"
                         "pat p1 = C4 . . .\nseq s1 = p1\n"
                         "channel 1 => inst pul seq s1\n", &p));
        composer_t c;
        composer_init(&c, &p);
        g_now += 100;
        press(&c, BTN_ENV);
        CHECK(composer_page(&c) == PG_ENV);
        c.now = g_now;
        turn(&c, ENC_PAGE, 1);
        CHECK(toast_is(&c, "PAGE: UNUSED HERE"));
        CHECK(c.wave_cursor == 0 && c.wave_scroll == 0);
        bax_song_free(&p);
    }
}

static page_t page_of_int(int p) {
    return (page_t)p;
}

static void test_screens(void) {
    static grid_t g, shown;
    bax_song_t s;
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    composer_t c;
    composer_init(&c, &s);
    g_now = 5000;

    /* Every page renders its title, K1-K4 strip and hint, and every knob has a value. */
    for (int inst = 0; inst < 4; inst++) {
        c.inst = (int16_t)inst;
        for (int p = 0; p < PG_COUNT; p++) {
            nav_init(&c.nav);
            if (p < SCREEN_COUNT) nav_goto(&c.nav, (screen_t)p);
            else nav_open(&c.nav, (page_t)p);
            CHECK(composer_page(&c) == (page_t)p);
            render(&c, &g);
            const char *title = nav_page_name((page_t)p);
            if (p == PG_ENV && composer_voice(&c) == BAX_VOICE_WAVE) title = "WAVE";
            else if (p == PG_ENV && composer_voice(&c) == BAX_VOICE_PULSE1 && c.env_sweep) title = "SWEEP";
            CHECK(row_starts(&g, 0, title));
            CHECK(g.cell[0][0].attr == GRID_ATTR(GC_WHITE, GC_BLUE));
            for (int k = 0; k < 4; k++) {
                char want[GRID_COLS + 1], got[GRID_COLS + 1];
                snprintf(want, sizeof(want), "K%d ", k + 1);
                CHECK(row_starts(&g, SCREEN_KNOB_FIRST_ROW + k, want));
                const char *label = ctl_knob_label((page_t)p, k, ctx_for(composer_voice(&c), 0));
                row_text(&g, SCREEN_KNOB_FIRST_ROW + k, got);
                CHECK(strncmp(got + 3, label, strlen(label) < 11 ? strlen(label) : 11) == 0);
                char val[24];
                screens_knob_value(&c, k, val, sizeof(val));
                if (strcmp(label, "UNUSED HERE") == 0) CHECK(val[0] == '\0');
                else CHECK(val[0] != '\0');
            }
            CHECK(row_has(&g, SCREEN_MESSAGE_ROW, "HOLD HOME FOR HELP"));
        }
    }
    c.inst = 0;

    /* Known values on known pages. */
    nav_init(&c.nav);
    char v[24];
    screens_knob_value(&c, 0, v, sizeof(v));
    CHECK(strcmp(v, "120") == 0);
    nav_goto(&c.nav, SCREEN_INSTRUMENT);
    screens_knob_value(&c, 0, v, sizeof(v));
    CHECK(strcmp(v, "50%") == 0);
    screens_knob_value(&c, 1, v, sizeof(v));
    CHECK(strcmp(v, "12") == 0); /* LEVEL = envelope start */
    screens_knob_value(&c, 2, v, sizeof(v));
    CHECK(strcmp(v, "1") == 0); /* PERIOD */
    nav_goto(&c.nav, SCREEN_PATTERN);
    screens_knob_value(&c, 0, v, sizeof(v));
    CHECK(strcmp(v, ".") == 0);
    screens_knob_value(&c, 2, v, sizeof(v));
    CHECK(strcmp(v, "p1") == 0);

    /* Pattern screen shows entered notes, holds, flags and the cursor. */
    CHECK_ST(edit_pattern_set_note(&s, 0, 0, 60), EDIT_OK);
    CHECK_ST(edit_pattern_set_note(&s, 0, 2, 64), EDIT_OK);
    CHECK_ST(edit_pattern_set_duration(&s, 0, 2, 3), EDIT_OK);
    CHECK_ST(edit_pattern_set_hold(&s, 0, 6), EDIT_OK);
    c.step = 0;
    render(&c, &g);
    CHECK(g.cell[3][4].ch == 'C' && g.cell[3][5].ch == '4');
    CHECK(g.cell[3][0].attr == GRID_ATTR(GC_BLACK, GC_YELLOW)); /* cursor row */
    CHECK(g.cell[4][0].attr != GRID_ATTR(GC_BLACK, GC_YELLOW));
    CHECK(g.cell[5][4].ch == 'E' && g.cell[5][5].ch == '4');
    CHECK(g.cell[6][4].ch == GCH_HOLD && g.cell[7][4].ch == GCH_HOLD); /* the held part of the 3-step note */
    CHECK(g.cell[9][4].ch == '-');                                    /* hold token */
    CHECK(row_has(&g, 2, "P1 16 STEPS"));
    CHECK(row_has(&g, 12, "STEP 1: NOTE C4 LEN 1"));
    c.step = 2;
    render(&c, &g);
    CHECK(row_has(&g, 12, "STEP 3: NOTE E4 LEN 3"));
    c.step = 9;
    render(&c, &g);
    CHECK(row_has(&g, 12, "STEP 10: REST") || row_has(&g, 12, "STEP 10: HOLD"));
    /* The right-hand column holds steps 9..16. */
    CHECK(g.cell[3][12].ch == ' ' && g.cell[3][14].ch == '9');

    /* Append position on a full pattern is a new page. */
    c.step = 16;
    render(&c, &g);
    CHECK(row_has(&g, 1, "PG 2/2"));
    CHECK(row_has(&g, 12, "STEP 17: END"));
    c.step = 0;

    /* Instrument screens: envelope graph for pulse, wave graph for wave. */
    c.inst = 0;
    nav_goto(&c.nav, SCREEN_INSTRUMENT);
    render(&c, &g);
    CHECK(row_has(&g, 9, "ENVELOPE")); /* the Instrument page previews the envelope */
    CHECK(g.cell[11][0].ch >= GCH_BAR1 && g.cell[11][0].ch <= GCH_BAR8);
    c.inst = 2;
    render(&c, &g);
    CHECK(row_has(&g, 9, "WAVE"));
    CHECK(row_has(&g, 1, "WAVE"));
    c.inst = 0;
    nav_open(&c.nav, PG_ENV);
    render(&c, &g);
    CHECK(row_has(&g, 9, "ENVELOPE")); /* the ENV page keeps the ramp */

    /* Song screen: lanes, mute marker, playhead. */
    nav_goto(&c.nav, SCREEN_SONG);
    render(&c, &g);
    CHECK(row_has(&g, 1, "BPM 120") && row_has(&g, 4, "LEAD") && row_has(&g, 4, "PULSE1"));
    CHECK(row_has(&g, 8, "BASS") && row_has(&g, 8, "WAVE") && row_has(&g, 10, "HAT"));
    CHECK(row_has(&g, 5, "S1"));
    mix_toggle_mute(&c.mix, 1);
    render(&c, &g);
    CHECK(row_has(&g, 6, "MUTE"));
    mix_reset(&c.mix);
    composer_set_playhead(&c, 50, 100);
    render(&c, &g);
    int full = 0;
    for (int col = 0; col < GRID_COLS; col++) full += g.cell[13][col].ch == GCH_FULL;
    CHECK(full == 12);
    c.play_total = 0;

    /* Mix screen. */
    nav_goto(&c.nav, SCREEN_MIX);
    c.mix.solo = 1u << 2;
    render(&c, &g);
    CHECK(row_has(&g, 1, "NOT SAVED"));
    CHECK(row_has(&g, 8, "SOLO"));
    CHECK(row_has(&g, 4, "OFF"));
    mix_reset(&c.mix);

    /* Sequence screen shows the tile text exactly as the song will be written. */
    nav_goto(&c.nav, SCREEN_SEQUENCE);
    CHECK_ST(edit_seq_set_oct(&s, 0, 0, 1), EDIT_OK);
    render(&c, &g);
    CHECK(row_has(&g, 3, "P1:OCT(1)"));
    CHECK(row_has(&g, 12, "1 TILES"));

    /* A refused pattern shows its reason, not a grid that cannot be edited. */
    bax_song_t t;
    bax_song_init(&t);
    CHECK(parse_text("chip gameboy\nbpm 120\ninst a type=pulse1\npat p = C4 . . . | E4 . . .\nseq s = p\nchannel 1 => inst a seq s\n", &t));
    composer_t c2;
    composer_init(&c2, &t);
    nav_goto(&c2.nav, SCREEN_PATTERN);
    render(&c2, &g);
    CHECK(edit_pattern_editable(&t, 0) != EDIT_OK);
    {
        char reason[GRID_COLS + 1];
        snprintf(reason, sizeof(reason), "%s", edit_status_text(edit_pattern_editable(&t, 0)));
        CHECK(row_starts(&g, 2, reason));
    }
    bax_song_free(&t);

    /* Help card: every control of every page is described. */
    for (int p = 0; p < PG_COUNT; p++) {
        nav_init(&c.nav);
        if (p < SCREEN_COUNT) nav_goto(&c.nav, (screen_t)p);
        else nav_open(&c.nav, (page_t)p);
        c.nav.help = 1;
        c.nav.home_down_at = 10000;
        int found[CTL_HELP_LINES] = { 0 };
        int cards = help_card_count(&c);
        CHECK(cards >= 2 && cards <= 4);
        for (int card = 0; card < cards; card++) {
            screens_render(&c, &g, 10000u + (uint32_t)card * HELP_CARD_PAGE_MS);
            char title[32];
            snprintf(title, sizeof(title), "HELP: %s", nav_page_name((page_t)p));
            CHECK(row_starts(&g, 0, title));
            CHECK(row_has(&g, SCREEN_HELP_FOOT_ROW, "RELEASE HOME"));
            for (int r = 1; r <= HELP_LINES_PER_CARD; r++) {
                char row[GRID_COLS + 1];
                row_text(&g, r, row);
                for (int i = GRID_COLS - 1; i >= 0 && row[i] == ' '; i--) row[i] = '\0';
                for (int line = 0; line < CTL_HELP_LINES; line++) {
                    ctl_control_t ctl = ctl_help_control(line);
                    if (strcmp(row, ctl_control_name(ctl)) != 0) continue;
                    found[line]++;
                    /* The job follows on the next one or two rows and nothing is cut. */
                    const char *label = ctl_job(page_of_int(p), ctl, ctx_for(composer_voice(&c), 0)).label;
                    if (ctl.kind == CTL_ENCODER && ctl.index <= ENC_K4) {
                        label = ctl_knob_label(page_of_int(p), ctl.index, ctx_for(composer_voice(&c), 0));
                    }
                    char want[64], got1[GRID_COLS + 1], got2[GRID_COLS + 1];
                    row_text(&g, r + 1, got1);
                    row_text(&g, r + 2, got2);
                    for (int i = GRID_COLS - 1; i >= 0 && got1[i] == ' '; i--) got1[i] = '\0';
                    for (int i = GRID_COLS - 1; i >= 0 && got2[i] == ' '; i--) got2[i] = '\0';
                    int two = got2[0] == ' ' && r + 2 <= HELP_LINES_PER_CARD;
                    snprintf(want, sizeof(want), "%s%s%s", got1 + 1, two ? " " : "", two ? got2 + 1 : "");
                    CHECK(strcmp(want, label) == 0);
                }
            }
        }
        for (int line = 0; line < CTL_HELP_LINES; line++) CHECK(found[line] == 1);
    }
    c.nav.help = 0;

    /* Dirty cells: a knob turn redraws a few cells, a page change redraws many. */
    nav_init(&c.nav);
    render(&c, &g);
    memset(&shown, 0, sizeof(shown));
    flush_stats_t st = { 0, 0, 0 };
    grid_flush(&shown, &g, count_run, &st);
    CHECK(st.cells > 100);
    turn(&c, ENC_K1, 1); /* tempo */
    render(&c, &g);
    memset(&st, 0, sizeof(st));
    grid_flush(&shown, &g, count_run, &st);
    CHECK(st.cells > 0 && st.cells < 20);
    nav_goto(&c.nav, SCREEN_MIX);
    render(&c, &g);
    memset(&st, 0, sizeof(st));
    grid_flush(&shown, &g, count_run, &st);
    CHECK(st.cells > 60);

    /* Toast text reaches the message row and times out. */
    nav_init(&c.nav);
    c.now = g_now;
    composer_message(&c, "LONG TOAST MESSAGE WRAPS HERE");
    render(&c, &g);
    CHECK(row_has(&g, SCREEN_MESSAGE_ROW, "LONG TOAST MESSAGE WRAPS"));
    CHECK(row_has(&g, SCREEN_MESSAGE_ROW + 1, "HERE")); /* wrapped at a word, nothing cut */
    g_now += COMPOSER_TOAST_MS + 1;
    render(&c, &g);
    CHECK(row_has(&g, SCREEN_MESSAGE_ROW, "HOLD HOME FOR HELP"));

    bax_song_free(&s);
}

static void test_compile(void) {
    bax_song_t s;
    bax_song_init(&s);
    CHECK_ST(edit_new_song(&s), EDIT_OK);
    gb_song_blob_t blob;
    char err[128];
    /* An empty song has nothing to play: it is refused, not crashed on. */
    if (gb_blob_build(&s, 44118, &blob, err, sizeof(err))) {
        CHECK(gb_stream_validate(&blob) != 0);
        gb_blob_free(&blob);
    }
    CHECK_ST(edit_pattern_set_note(&s, 0, 0, 60), EDIT_OK);
    CHECK_ST(edit_pattern_set_duration(&s, 0, 0, 4), EDIT_OK);
    CHECK_ST(edit_pattern_set_note(&s, 0, 8, 67), EDIT_OK);
    CHECK_ST(edit_pattern_set_note(&s, 1, 0, 64), EDIT_OK);
    CHECK_ST(edit_pattern_set_note(&s, 2, 0, 36), EDIT_OK);
    CHECK_ST(edit_pattern_set_note(&s, 3, 2, 60), EDIT_OK);
    CHECK(gb_blob_build(&s, 44118, &blob, err, sizeof(err)));
    CHECK(gb_stream_validate(&blob) == 0 && blob.event_count == 5);

    /* Mix screen: the stream's channel mask (default = the exact offline mix). */
    {
        enum { BLOCKS = 120, BLK = 256 }; /* 0.7 s: past the hat's note-on at step 2 */
        static gb_sample_t full[BLOCKS * BLK], one[BLOCKS * BLK], none[BLOCKS * BLK], mid[BLOCKS * BLK];
        gb_stream_t st;
        gb_stream_init(&st, &blob);
        CHECK(st.chan_mask == 0x0Fu);
        gb_stream_play(&st);
        for (int b = 0; b < BLOCKS; b++) gb_stream_render_block(&st, full + b * BLK, BLK);

        gb_stream_init(&st, &blob);
        st.chan_mask = 0x01u;
        gb_stream_play(&st);
        for (int b = 0; b < BLOCKS; b++) gb_stream_render_block(&st, one + b * BLK, BLK);

        gb_stream_init(&st, &blob);
        st.chan_mask = 0x00u;
        gb_stream_play(&st);
        for (int b = 0; b < BLOCKS; b++) gb_stream_render_block(&st, none + b * BLK, BLK);

        int nz_full = 0, nz_one = 0, nz_none = 0, differ = 0;
        for (int i = 0; i < BLOCKS * BLK; i++) {
            nz_full += full[i] != 0;
            nz_one += one[i] != 0;
            nz_none += none[i] != 0;
            differ += full[i] != one[i];
        }
        CHECK(nz_full > 0 && nz_one > 0 && nz_one < nz_full + 1 && differ > 0);
        CHECK(nz_none == 0);

        /* Muting while playing cuts the sound at the next block; un-muting brings later notes back. */
        gb_stream_init(&st, &blob);
        gb_stream_play(&st);
        for (int b = 0; b < 4; b++) gb_stream_render_block(&st, mid + b * BLK, BLK);
        st.chan_mask = 0x00u;
        for (int b = 4; b < 8; b++) gb_stream_render_block(&st, mid + b * BLK, BLK);
        int nz_cut = 0;
        for (int i = 4 * BLK; i < 8 * BLK; i++) nz_cut += mid[i] != 0;
        CHECK(nz_cut == 0);
        st.chan_mask = 0x0Fu;
        for (int b = 8; b < BLOCKS; b++) gb_stream_render_block(&st, mid + b * BLK, BLK);
        int nz_back = 0;
        for (int i = 8 * BLK; i < BLOCKS * BLK; i++) nz_back += mid[i] != 0;
        CHECK(nz_back > 0);
        /* Blocks before the mute are identical to the unmuted render. */
        CHECK(memcmp(mid, full, 4 * BLK * sizeof(gb_sample_t)) == 0);
    }
    gb_blob_free(&blob);
    /* Editing the model changes what compiles. */
    CHECK_ST(edit_set_bpm(&s, 60), EDIT_OK);
    CHECK(gb_blob_build(&s, 44118, &blob, err, sizeof(err)));
    uint32_t slow = blob.total_frames;
    gb_blob_free(&blob);
    CHECK_ST(edit_set_bpm(&s, 240), EDIT_OK);
    CHECK(gb_blob_build(&s, 44118, &blob, err, sizeof(err)));
    CHECK(blob.total_frames < slow);
    gb_blob_free(&blob);
    dump_song(&s, "four_channel_loop");
    CHECK(idempotent(&s, "four channel loop"));
    bax_song_free(&s);
}

/* ------------------------------------------------------------------------ */
/* Fixtures                                                                  */
/* ------------------------------------------------------------------------ */

static char *read_file(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)sz + 1);
    size_t rd = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    buf[rd] = '\0';
    return buf;
}

static void test_fixture(const char *path, int *editable, int *refused, int *songs) {
    char *text = read_file(path);
    if (!text) {
        printf("FAIL: cannot read %s\n", path);
        g_fail++;
        return;
    }
    bax_song_t s;
    bax_error_t err;
    if (!bax_song_parse(text, strlen(text), &s, &err)) {
        free(text);
        return; /* a refused fixture is the parser's business (engine tests) */
    }
    free(text);
    (*songs)++;

    for (size_t p = 0; p < s.pattern_count; p++) {
        char *before = write_text(&s);
        edit_status_t ed = edit_pattern_editable(&s, p);
        if (ed == EDIT_OK) {
            (*editable)++;
            size_t total = total_steps(&s, p);
            if (total > 0) {
                int midi = 60;
                edit_status_t st = edit_pattern_set_note(&s, p, 0, midi);
                if (st != EDIT_OK) {
                    printf("FAIL %s pattern %s: set_note -> %s\n", path, s.patterns[p].name, edit_status_text(st));
                    g_fail++;
                }
            }
            edit_status_t st = edit_pattern_resize(&s, p, total + 1);
            if (total + 1 <= EDIT_PAT_MAX_STEPS && st != EDIT_OK) {
                printf("FAIL %s pattern %s: resize -> %s\n", path, s.patterns[p].name, edit_status_text(st));
                g_fail++;
            }
        } else {
            (*refused)++;
            CHECK(ed == EDIT_PAT_SYNTAX || ed == EDIT_PAT_TOKEN);
            CHECK_ST(edit_pattern_set_note(&s, p, 0, 60), ed);
            char *after = write_text(&s);
            if (strcmp(before, after) != 0) {
                printf("FAIL %s pattern %s: refused edit changed the song\n", path, s.patterns[p].name);
                g_fail++;
            }
            bax_free(after);
        }
        bax_free(before);
    }
    for (size_t q = 0; q < s.sequence_count; q++) {
        if (s.sequences[q].item_count == 0) continue;
        int has_repeat = strchr(s.sequences[q].items[0].raw, '*') != NULL;
        edit_status_t st = edit_seq_set_oct(&s, q, 0, 1);
        if (st != (has_repeat ? EDIT_SEQ_REPEAT : EDIT_OK)) {
            printf("FAIL %s seq %s: set_oct -> %s\n", path, s.sequences[q].name, edit_status_text(st));
            g_fail++;
        }
    }
    for (size_t i = 0; i < s.instrument_count; i++) edit_inst_adjust(&s, i, IP_VOL, 0, -1);
    edit_adjust_bpm(&s, 1);
    int ok = idempotent(&s, path);
    (void)ok;
    bax_song_free(&s);
}

/* ------------------------------------------------------------------------ */
/* Memory pressure                                                           */
/* ------------------------------------------------------------------------ */

static void test_oom(void) {
    static uint64_t pool[8192]; /* 64 KiB, 8-byte aligned */
    int refused_runs = 0;
    for (size_t kb = 1; kb <= 40; kb++) {
        CHECK(bax_mem_use_pool(pool, kb * 1024));
        bax_song_t s;
        bax_song_init(&s);
        edit_status_t st = edit_new_song(&s);
        if (st != EDIT_OK) {
            CHECK(st == EDIT_NOMEM);
            refused_runs++;
        }
        /* Keep editing under pressure: every outcome is OK or a named refusal. */
        for (size_t i = 0; i < s.pattern_count; i++) {
            edit_status_t e = edit_pattern_set_note(&s, i, 0, 60);
            CHECK(e == EDIT_OK || e == EDIT_NOMEM);
            e = edit_pattern_resize(&s, i, 40);
            CHECK(e == EDIT_OK || e == EDIT_NOMEM);
            e = edit_seq_insert(&s, i < s.sequence_count ? i : 0, 0, i);
            CHECK(e == EDIT_OK || e == EDIT_NOMEM || e == EDIT_NOT_FOUND);
        }
        size_t vi;
        edit_status_t e = edit_effect_new(&s, BAX_EFFECT_VIBRATO, &vi);
        CHECK(e == EDIT_OK || e == EDIT_NOMEM);
        /* The model always stays writable. */
        static char buf[64 * 1024];
        size_t len;
        CHECK(bax_song_write(&s, buf, sizeof(buf), &len));
        bax_song_free(&s);
        CHECK(bax_mem_live_blocks() == 0);
        CHECK(bax_mem_use_libc());
    }
    CHECK(refused_runs > 0); /* the sweep really hit exhaustion */
}

/* ------------------------------------------------------------------------ */

/* `test_composer --screens`: print every page as text (used for docs/ui/screens.md). */
static int print_screens(void) {
    static grid_t g;
    bax_song_t s;
    bax_song_init(&s);
    if (edit_new_song(&s) != EDIT_OK) return 1;
    composer_t c;
    composer_init(&c, &s);
    g_now = 1000;
    static const int notes[] = { 60, 64, 67, 72 };
    for (int i = 0; i < 4; i++) edit_pattern_set_note(&s, 0, (size_t)i * 4, notes[i]);
    edit_pattern_set_duration(&s, 0, 4, 2);
    edit_pattern_set_effect(&s, 0, 0, "");
    size_t e;
    edit_effect_new(&s, BAX_EFFECT_VIBRATO, &e);
    edit_effect_new(&s, BAX_EFFECT_ARPEGGIO, &e);
    edit_seq_insert(&s, 0, 1, 1);
    edit_seq_set_oct(&s, 0, 1, -1);
    c.step = 4;
    c.vib_eff = (int16_t)edit_effect_nth(&s, BAX_EFFECT_VIBRATO, 0);
    c.arp_eff = (int16_t)edit_effect_nth(&s, BAX_EFFECT_ARPEGGIO, 0);
    c.mix.mute = 1u << 3;
    composer_set_playhead(&c, 30, 100);
    printf("# Screens (text preview)\n\n");
    printf("Text dump of the legacy character-grid renderer (`grid.c`), generated by\n");
    printf("`host/tests/composer/test_composer --screens` (`make controls-matrix`). The\n");
    printf("on-device UI is the pixel-canvas renderer (feature 005 D9); see\n");
    printf("[screenshots/](screenshots/README.md) for the authoritative frames.\n\n");
    printf("Row 0 of every page is the title bar: page name, `EDIT` (while the modifier is\n");
    printf("held), the octave shift (`OCT+0`, `OCT-1`, ... for note entry and audition), and\n");
    printf("the transport. The canvas renderer draws the transport as a play triangle or a\n");
    printf("stop square followed by `PLAY` / `STOP`; a character cell cannot hold the shape,\n");
    printf("so the icon is missing from this preview.\n\n");
    for (int p = 0; p < PG_COUNT; p++) {
        nav_init(&c.nav);
        c.inst = (p == PG_ENV) ? 2 : 0;
        if (p < SCREEN_COUNT) nav_goto(&c.nav, (screen_t)p);
        else nav_open(&c.nav, (page_t)p);
        screens_render(&c, &g, g_now);
        char snap[GRID_COLS * GRID_ROWS + GRID_ROWS + 1];
        grid_snapshot(&g, snap);
        printf("[%s]\n+------------------------+\n", nav_page_name((page_t)p));
        for (int r = 0; r < GRID_ROWS; r++) printf("|%.*s|\n", GRID_COLS, snap + r * (GRID_COLS + 1));
        printf("+------------------------+\n\n");
    }
    nav_init(&c.nav);
    nav_goto(&c.nav, SCREEN_PATTERN);
    c.nav.help = 1;
    c.nav.home_down_at = 1000;
    for (int card = 0; card < help_card_count(&c); card++) {
        screens_render(&c, &g, 1000u + (uint32_t)card * HELP_CARD_PAGE_MS);
        char snap[GRID_COLS * GRID_ROWS + GRID_ROWS + 1];
        grid_snapshot(&g, snap);
        printf("[HELP card %d]\n+------------------------+\n", card + 1);
        for (int r = 0; r < GRID_ROWS; r++) printf("|%.*s|\n", GRID_COLS, snap + r * (GRID_COLS + 1));
        printf("+------------------------+\n\n");
    }
    bax_song_free(&s);
    return 0;
}

/* `test_composer --matrix`: print the control table as markdown (docs/ui/controls-matrix.md). */
static int print_matrix(void) {
    printf("# Controls matrix (feature 005)\n\n");
    printf("Generated from `host/composer/controls.c` by `host/tests/composer/test_composer --matrix`\n");
    printf("(`make controls-matrix`). Do not edit by hand: change `controls.c` and regenerate.\n");
    printf("`tools/test-composer` checks that every control has a job (or an explicit \"unused here\")\n");
    printf("on every page.\n\n");
    printf("**Hardware status:** all 14 raw ids are identified (T034, verified on a real FM-1).\n");
    printf("The spec's PRESETS, ALGORITHM and SCL labels do not exist as buttons on the device.\n\n");
    printf("**EDIT combos** (they change what a knob does, so they are not in the knob table):\n");
    printf("Song builder `EDIT+K1` = change/append the tile's pattern; Pattern `EDIT+K3` = rename the\n");
    printf("pattern, `EDIT+K4` = the note's own instrument switch; Mix `EDIT+SELECT` = solo,\n");
    printf("Sequence `EDIT+SELECT` = remove tile, `EDIT+CURSOR` = move tile.\n\n");
    printf("## Raw button ids\n\n| raw id | button |\n|---|---|\n");
    for (int i = 0; i < CTL_RAW_BUTTONS; i++) {
        ctl_button_t b = ctl_button_from_raw(i);
        printf("| %d | %s |\n", i, b == BTN_NONE ? "unidentified (T034)" : ctl_button_name(b));
    }
    printf("\n## Encoders\n\n| id | role |\n|---|---|\n");
    for (int e = 0; e < ENC_COUNT; e++) {
        ctl_control_t k = { CTL_ENCODER, (uint8_t)e };
        printf("| %d | %s |\n", e, ctl_control_name(k));
    }
    for (int p = 0; p < PG_COUNT; p++) {
        static const int instr_voice[4] = { BAX_VOICE_PULSE1, BAX_VOICE_PULSE2,
                                            BAX_VOICE_NOISE, BAX_VOICE_WAVE };
        static const char *const instr_suffix[4] = {
            " (pulse 1 voice)", " (pulse 2 voice)", " (noise voice)", " (wave voice)"
        };
        static const char *const env_suffix[4] = {
            " (pulse 1 envelope)", " (pulse 1 sweep)", " (pulse 2/noise envelope)", " (wave voice)"
        };
        int variants = (p == PG_INSTRUMENT || p == PG_ENV) ? 4
                       : ((p == PG_SONG || p == PG_SEQUENCE) ? 2 : 1);
        for (int shape = 0; shape < variants; shape++) {
            int structured = (p == PG_SONG || p == PG_SEQUENCE) && shape == 1;
            int voice = 0, sweep = 0;
            const char *suffix = "";
            if (p == PG_SONG || p == PG_SEQUENCE) {
                suffix = structured ? " (structured song)" : " (classic song)";
            } else if (p == PG_INSTRUMENT) {
                voice = instr_voice[shape];
                suffix = instr_suffix[shape];
            } else if (p == PG_ENV) {
                if (shape < 2) { voice = BAX_VOICE_PULSE1; sweep = shape; }
                else if (shape == 2) voice = BAX_VOICE_PULSE2;
                else voice = BAX_VOICE_WAVE;
                suffix = env_suffix[shape];
            }
            ctl_ctx_t ctx = { voice, structured, sweep };
            printf("\n## %s%s\n\n| control | job |\n|---|---|\n", nav_page_name((page_t)p), suffix);
            for (int l = 0; l < CTL_HELP_LINES; l++) {
                ctl_control_t k = ctl_help_control(l);
                ctl_job_t j = ctl_job((page_t)p, k, &ctx);
                printf("| %s | %s%s |\n", ctl_control_name(k), j.label, j.unused ? " (unused here)" : "");
            }
            printf("\nK1-K4 labels: ");
            for (int k = 0; k < 4; k++) printf("%s%s", k ? ", " : "", ctl_knob_label((page_t)p, k, &ctx));
            printf("%s\n", suffix);
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    int first = 1;
    if (argc >= 2 && strcmp(argv[1], "--matrix") == 0) return print_matrix();
    if (argc >= 2 && strcmp(argv[1], "--screens") == 0) return print_screens();
    if (argc >= 3 && strcmp(argv[1], "--out") == 0) {
        g_out_dir = argv[2];
        first = 3;
    }

    test_steps();
    test_nav();
    test_controls();
    test_edit_song();
    test_edit_instruments();
    test_edit_effects();
    test_edit_patterns();
    test_edit_sequences();
    test_edit_sections_forms();
    test_builder_edges();
    test_mix();
    test_solo_song();
    test_controller();
    test_grid();
    test_glyphs();
    test_screens();
    test_song_shape_labels();
    test_page_knob();
    test_review_fixes();
    test_compile();
    test_oom();

    int editable = 0, refused = 0, songs = 0;
    for (int i = first; i < argc; i++) test_fixture(argv[i], &editable, &refused, &songs);
    if (argc > first) {
        printf("fixtures: %d songs, %d patterns editable, %d refused with a named reason\n", songs, editable, refused);
    }

    if (g_fail) {
        printf("FAIL: %d of %d composer checks failed\n", g_fail, g_checks);
        return 1;
    }
    printf("PASS: %d composer checks\n", g_checks);
    return 0;
}
