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
 * Canvas screen renderer host test (feature 005 D9).
 *
 * Renders every composer page through screens_render_canvas() and writes one
 * PPM per page to `dir` (default docs/ui/screenshots). Also asserts basic
 * pixel invariants: the title bar is painted and every page produces at least
 * one dirty rect.
 *
 *   test_canvas [dir]
 */

#include "composer.h"
#include "controls.h"
#include "edit.h"
#include "canvas.h"
#include "nav.h"
#include "screens.h"
#include "song_parse.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t g_pixels[CANVAS_W * CANVAS_H];
static int g_fail;

/* Render the current page into g_pixels (no output file). */
static void render_only(composer_t *c) {
    canvas_t cv;
    canvas_init(&cv, g_pixels, 0);
    c->redraw = CW_ALL;
    screens_render_canvas(c, &cv, 0);
}

static int px(int x, int y) {
    return g_pixels[y * CANVAS_W + x];
}

static int has_colour(int x0, int y0, int w, int h, int col) {
    uint16_t want = canvas_palette[col];
    int x, y;
    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            if (px(x, y) == want) return 1;
    return 0;
}

/* FNV-1a over a pixel region, for "the graph changed" assertions. */
static uint32_t region_hash(int x0, int y0, int w, int h) {
    uint32_t hsh = 2166136261u;
    int x, y;
    for (y = y0; y < y0 + h; y++) {
        for (x = x0; x < x0 + w; x++) {
            hsh ^= g_pixels[y * CANVAS_W + x];
            hsh *= 16777619u;
        }
    }
    return hsh;
}

static void check(int ok, const char *what) {
    if (!ok) {
        printf("FAIL: %s\n", what);
        g_fail++;
    }
}

static void turn(composer_t *c, ctl_encoder_t e, int d) {
    composer_encoder(c, e, d);
}

static void dump(composer_t *c, const char *name, const char *dir) {
    canvas_t cv;
    canvas_init(&cv, g_pixels, 0);
    c->redraw = CW_ALL;
    screens_render_canvas(c, &cv, 0);

    /* Invariants: title bar painted blue, and something was drawn. */
    if (cv.pixels[2 * CANVAS_W + 2] != canvas_palette[C_BLUE]) {
        printf("FAIL: %s title bar not blue\n", name);
        g_fail++;
    }
    if (canvas_dirty_count(&cv) == 0) {
        printf("FAIL: %s produced no dirty rects\n", name);
        g_fail++;
    }

    char path[512];
    snprintf(path, sizeof(path), "%s/%s.ppm", dir, name);
    size_t sz = canvas_ppm_size();
    char *buf = (char *)malloc(sz);
    if (!buf) {
        printf("FAIL: out of memory writing %s\n", path);
        g_fail++;
        return;
    }
    size_t n = canvas_ppm_write(&cv, buf);
    FILE *f = fopen(path, "wb");
    if (!f) {
        printf("FAIL: cannot open %s\n", path);
        free(buf);
        g_fail++;
        return;
    }
    fwrite(buf, 1, n, f);
    fclose(f);
    free(buf);
    printf("ok    %-14s %zu bytes\n", name, n);
}

static void goto_page(composer_t *c, page_t page) {
    if ((int)page < (int)SCREEN_COUNT) {
        nav_goto(&c->nav, (screen_t)page);
    } else {
        nav_goto(&c->nav, SCREEN_SONG);
        nav_open(&c->nav, page);
    }
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : "docs/ui/screenshots";

    /* Classic song: parsed from source so inline vol:/inst flags and note
       effects reach the pattern cells exactly as a real song would. */
    static const char *const k_demo =
        "chip gameboy\n"
        "bpm 120\n"
        "inst lead type=pulse1 duty=50 env=gb:13,down,1\n"
        "inst harm type=pulse2 duty=25 env=gb:10,down,2\n"
        "inst bass type=wave volume=100 wave=[0,2,4,6,8,10,12,14,15,14,12,10,8,6,4,2,4,6,8,10,12,14,15,15,14,12,10,8,6,4,2,0]\n"
        "inst hat type=noise gb:width=15 env=gb:5,down,1\n"
        "effect wob = vib:6,4\n"
        "pat p1 = C4:2 . vol:9 inst lead E4<wob>:3 G4 . . . hat . . . .\n"
        "pat p2 = inst harm . . . . E5 . . . . . . . . .\n"
        "pat p3 = inst bass C3 . . . . . . . . . . . . . .\n"
        "pat p4 = inst hat hat . hat . . . . . . . . . . .\n"
        "seq s1 = p1 p2\n"
        "seq s2 = p3\n"
        "seq s3 = p4\n"
        "channel 1 => inst lead seq s1\n"
        "channel 2 => inst harm seq s2\n"
        "channel 3 => inst bass seq s3\n"
        "channel 4 => inst hat seq s3\n";

    bax_song_t song;
    bax_song_init(&song);
    {
        bax_error_t err;
        if (!bax_song_parse(k_demo, strlen(k_demo), &song, &err)) {
            printf("FAIL: demo song parse: %s\n", err.message);
            return 1;
        }
    }

    composer_t c;
    composer_init(&c, &song);

    dump(&c, "song-classic", dir);
    goto_page(&c, PG_SEQUENCE);
    dump(&c, "sequence", dir);
    goto_page(&c, PG_PATTERN);
    dump(&c, "pattern", dir);

    /* Pattern cell vocabulary: note text, length bar, sustain, hit name and the
       three badge chips (FX, INST, VOL) all at once on one note. Grid origin is
       (6, CV_BODY_Y+24) with 26 px cells on a 28 px pitch. */
    {
        int i;
        render_only(&c);
        for (i = 0; i < 15; i++) {
            int x = 6 + (i % 8) * 28, y = 44 + (i / 8) * 28;
            /* Rest cells stay dim: their dot is grey, not a note colour. */
            if (i == 2 || i == 7 || i == 8 || i == 9 || i == 12) {
                check(!has_colour(x + 1, y + 1, 24, 24, C_GREEN), "rest cell not green");
            }
        }
        /* Step 1 (index 0): C4 with len 2 -> name text + length bar at the edge. */
        check(has_colour(10, 49, 4, 5, C_BLACK), "note name drawn on step 1");
        check(px(10, 66) == canvas_palette[C_BLACK], "length bar on step 1");
        /* Step 2 (index 1): the sustain of that note. */
        check(px(6 + 28 + 13, 44 + 5) == canvas_palette[C_CH3], "sustain cell on step 2");
        /* Step 4 (index 3): E4 with effect + instrument + volume -> 3 chips. */
        check(px(6 + 3 * 28 + 13, 44 + 6) == canvas_palette[C_GREEN], "note cell on step 4");
        check(px(95, 60) == canvas_palette[C_RED], "effect chip on step 4");
        check(px(101, 60) == canvas_palette[C_WHITE], "instrument chip on step 4");
        check(px(107, 60) == canvas_palette[C_YELLOW], "volume chip on step 4");
        /* Step 11 (index 10): named hit -> magenta with its name. */
        check(px(6 + 2 * 28 + 13, 44 + 28 + 13) == canvas_palette[C_MAGENTA], "hit cell on step 11");
        check(has_colour(6 + 2 * 28 + 2, 44 + 28 + 6, 22, 5, C_BLACK), "hit name drawn on step 11");
        /* Step 16 (index 15): the append slot. */
        check(!has_colour(6 + 7 * 28 + 1, 44 + 28 + 1, 24, 24, C_GREEN), "append slot is empty");
        /* The header line names the channel and the instrument that will sound. */
        check(has_colour(4, 33, 60, 5, C_CYAN) || has_colour(4, 33, 60, 5, C_GREEN),
              "pattern header shows channel + instrument");
    }

    /* Dialogs: the "new pattern?" confirm and the rename entry. */
    turn(&c, ENC_K3, 4); /* walk to the last pattern */
    turn(&c, ENC_K3, 1); /* past it: ask first */
    dump(&c, "dialog-new-pattern", dir);
    composer_button(&c, BTN_HOME, 1, 0);
    composer_button(&c, BTN_HOME, 0, 0);
    turn(&c, ENC_K3, -1);
    composer_button(&c, BTN_EDIT, 1, 0);
    turn(&c, ENC_K3, 1);
    composer_button(&c, BTN_EDIT, 0, 0);
    dump(&c, "dialog-rename", dir);
    composer_button(&c, BTN_HOME, 1, 0);
    composer_button(&c, BTN_HOME, 0, 0);
    /* The dialog's CANCELLED toast is a test artifact: drop it so the page
       frames show the page's own message line, not a dialog result. */
    c.toast_on = 0;

    goto_page(&c, PG_INSTRUMENT);
    dump(&c, "instrument", dir);
    goto_page(&c, PG_MIX);
    dump(&c, "mix", dir);
    goto_page(&c, PG_ENV);
    dump(&c, "envelope", dir);

    /* Wave instrument: the real wave drawing and its current 16-sample block
       (feature 015). PAGE walks the cursor by 16; the whole wave stays drawn. */
    c.inst = 2; /* bass: a 32-sample wave in the demo song */
    goto_page(&c, PG_INSTRUMENT);
    c.wave_cursor = 16;
    dump(&c, "instrument-wave", dir);
    goto_page(&c, PG_ENV);
    c.wave_cursor = 16;
    dump(&c, "envelope-wave", dir);
    c.inst = 3; /* hat: a noise instrument */
    goto_page(&c, PG_INSTRUMENT);
    dump(&c, "instrument-noise", dir);
    c.inst = 0;
    c.wave_cursor = 0;

    goto_page(&c, PG_LFO);
    dump(&c, "vibrato", dir);
    goto_page(&c, PG_FX);
    dump(&c, "effects", dir);
    goto_page(&c, PG_ARP);
    dump(&c, "arpeggio", dir);
    goto_page(&c, PG_GLOBAL);
    dump(&c, "settings", dir);

    /* Feature 016: the Instrument page draws each voice's signature, and the
       ENV page owns the wave cursor. */
    {
        const int gy = 42, gw = CANVAS_W - 8, gh = 96; /* the graph box */
        int keep = c.inst;
        uint32_t a, b;
        goto_page(&c, PG_INSTRUMENT);

        /* Envelope: a level change must change the preview. */
        c.inst = 0;
        render_only(&c);
        a = region_hash(4, gy, gw, gh);
        edit_inst_adjust(&song, 0, IP_ENV_LEVEL, 0, -3);
        render_only(&c);
        b = region_hash(4, gy, gw, gh);
        check(a != b, "envelope preview changes with the level");
        edit_inst_adjust(&song, 0, IP_ENV_LEVEL, 0, 3);
        render_only(&c);

        /* Duty: unset draws as 50%, and the four hardware stops differ. */
        song.instruments[0].duty_x1000 = 0;
        render_only(&c);
        a = region_hash(4, gy, gw, gh);
        song.instruments[0].duty_x1000 = 50000;
        render_only(&c);
        check(a == region_hash(4, gy, gw, gh), "unset duty draws as 50%");
        song.instruments[0].duty_x1000 = 12500;
        render_only(&c);
        a = region_hash(4, gy, gw, gh);
        song.instruments[0].duty_x1000 = 75000;
        render_only(&c);
        b = region_hash(4, gy, gw, gh);
        check(a != b, "duty graph changes with the duty value");

        /* Noise: width 7 and 15 must draw different patterns. */
        c.inst = 3; /* hat */
        song.instruments[3].noise_width = 7;
        render_only(&c);
        a = region_hash(4, gy, gw, gh);
        song.instruments[3].noise_width = 15;
        render_only(&c);
        b = region_hash(4, gy, gw, gh);
        check(a != b, "noise graph changes with the width");

        /* Wave: the Instrument page is a preview (no cursor); ENV is the editor. */
        c.inst = 2; /* bass */
        song.instruments[0].duty_x1000 = 50000;
        c.wave_cursor = 16;
        nav_goto(&c.nav, SCREEN_INSTRUMENT);
        render_only(&c);
        check(!has_colour(4, gy, gw, gh, C_WHITE), "instrument preview has no wave cursor");
        nav_open(&c.nav, PG_ENV);
        render_only(&c);
        check(has_colour(4, gy, gw, gh, C_WHITE), "ENV wave editor shows the cursor");
        c.inst = keep;
    }

    /* Feature 016 dialogs + long-name header. */
    {
        char saved[BAX_MAX_NAME_LEN];
        strcpy(saved, song.instruments[0].name);
        c.inst = 2; /* bass wave */
        goto_page(&c, PG_ENV);
        turn(&c, ENC_K3, 1);
        check(composer_modal(&c) == COMPOSER_MODAL_PICK_WAVE, "K3 opens PICK WAVE");
        dump(&c, "dialog-pick-wave", dir);
        turn(&c, ENC_CURSOR, 2);
        composer_button(&c, BTN_SELECT, 1, 0);
        composer_button(&c, BTN_SELECT, 0, 0);
        check(composer_modal(&c) == COMPOSER_MODAL_CONFIRM_WAVE, "picker asks before replacing");
        dump(&c, "dialog-confirm-wave", dir);
        composer_button(&c, BTN_HOME, 1, 0);
        composer_button(&c, BTN_HOME, 0, 0);
        check(composer_modal(&c) == COMPOSER_MODAL_NONE, "HOME keeps the wave");
        c.toast_on = 0; /* the cancel toast is a test artifact in the next frame */

        c.inst = 0; /* lead, pulse 1 */
        goto_page(&c, PG_ENV);
        check(c.env_sweep == 0, "ENV starts on the envelope");
        composer_button(&c, BTN_SELECT, 1, 0);
        composer_button(&c, BTN_SELECT, 0, 0);
        check(c.env_sweep == 1, "SEL switches to SWEEP");
        turn(&c, ENC_K1, 2);
        turn(&c, ENC_K2, 2);
        turn(&c, ENC_K3, 3);
        dump(&c, "sweep-view", dir);
        composer_button(&c, BTN_SELECT, 1, 0);
        composer_button(&c, BTN_SELECT, 0, 0);
        check(c.env_sweep == 0, "SEL switches back to ENVELOPE");
        c.toast_on = 0;

        /* New instrument: CURSOR past the last one asks first. */
        c.inst = (int16_t)(song.instrument_count - 1);
        goto_page(&c, PG_INSTRUMENT);
        turn(&c, ENC_CURSOR, 1);
        check(composer_modal(&c) == COMPOSER_MODAL_NEW_INSTRUMENT, "CURSOR past last asks NEW INSTRUMENT");
        dump(&c, "dialog-new-instrument", dir);
        composer_button(&c, BTN_HOME, 1, 0);
        composer_button(&c, BTN_HOME, 0, 0);
        c.toast_on = 0;

        /* Type picker creates a disposable instrument; EDIT+K4 asks before delete. */
        composer_button(&c, BTN_EDIT, 1, 0);
        composer_button(&c, BTN_SELECT, 1, 0);
        composer_button(&c, BTN_SELECT, 0, 0);
        turn(&c, ENC_K2, 2); /* CURSOR/K1/K2/PAGE pick the type: WAVE */
        composer_button(&c, BTN_SELECT, 1, 0);
        composer_button(&c, BTN_SELECT, 0, 0);
        composer_button(&c, BTN_EDIT, 0, 0);
        c.toast_on = 0;
        check(composer_voice(&c) == BAX_VOICE_WAVE, "type picker made a WAVE instrument");
        turn(&c, ENC_CURSOR, 0);
        composer_button(&c, BTN_EDIT, 1, 0);
        turn(&c, ENC_K4, 1); /* EDIT+K3 rename, EDIT+K4 delete */
        check(composer_modal(&c) == COMPOSER_MODAL_DELETE_INSTRUMENT,
              "EDIT+K4 asks before deleting");
        dump(&c, "dialog-delete-instrument", dir);
        composer_button(&c, BTN_HOME, 1, 0);
        composer_button(&c, BTN_HOME, 0, 0);
        composer_button(&c, BTN_EDIT, 0, 0);
        c.toast_on = 0;

        /* Long name: the header must fit and the voice label stay right-aligned. */
        strcpy(song.instruments[0].name, "MELODY_HOLD_VERY_LONG_INSTRUMENT");
        c.inst = 0;
        goto_page(&c, PG_INSTRUMENT);
        dump(&c, "instrument-long-name", dir);
        strcpy(song.instruments[0].name, saved);
        c.inst = 0;
    }

    /* Help card overlay (HOME held) on the Pattern page. */
    c.nav.help = 1;
    goto_page(&c, PG_PATTERN);
    dump(&c, "help", dir);
    c.nav.help = 0;

    /* Structured song with realistic long names (exercise tile clipping). */
    bax_song_t ss;
    bax_song_init(&ss);
    if (edit_new_song(&ss) != EDIT_OK) {
        printf("FAIL: edit_new_song (structured)\n");
        return 1;
    }
    strcpy(ss.patterns[0].name, "PHRASE_A");
    strcpy(ss.patterns[1].name, "HARM_A");
    strcpy(ss.patterns[2].name, "BASS_A");
    strcpy(ss.patterns[3].name, "DRUMS_A");

    {
        static const char *const sects[4] = { "THEME", "BUILD", "TURN", "REPRISE" };
        size_t f_idx = 0;
        int k;
        edit_form_new(&ss, &f_idx);
        for (k = 0; k < 4; k++) {
            size_t sec = 0;
            edit_section_new(&ss, &sec);
            strcpy(ss.sections[sec].name, sects[k]);
            edit_section_insert_pattern(&ss, sec, 0, 0, (size_t)(k % 4));
            edit_section_insert_pattern(&ss, sec, 1, 0, 1);
            edit_section_insert_pattern(&ss, sec, 2, 0, 2);
            edit_section_insert_pattern(&ss, sec, 3, 0, 3);
            edit_form_insert(&ss, f_idx, (size_t)k, sec);
        }
        edit_auto_form_set(&ss, f_idx);
    }

    composer_t cs;
    composer_init(&cs, &ss);
    dump(&cs, "song-structured", dir);
    goto_page(&cs, PG_SEQUENCE);
    dump(&cs, "sequence-structured", dir);
    goto_page(&cs, PG_INSTRUMENT);
    dump(&cs, "instrument-structured", dir);
    goto_page(&cs, PG_MIX);
    dump(&cs, "mix-structured", dir);

    /* Title-bar vocabulary: EDIT chip, "OCT±n" octave shift, and the transport
       drawn as an icon (play triangle / stop square) followed by the word. The
       cluster is right-aligned on the 240 px bar: octave 144..183, icon
       192..199, PLAY/STOP 204..235, and the EDIT chip 114..135 while held. */
    {
        goto_page(&c, PG_SONG);
        composer_set_playing(&c, 0);
        render_only(&c);
        check(has_colour(192, 5, 8, 10, C_GREY), "stopped: grey stop square");
        check(has_colour(204, 5, 32, 10, C_GREY), "stopped: STOP word drawn");
        check(!has_colour(192, 5, 44, 10, C_GREEN), "stopped: transport not green");
        check(has_colour(144, 5, 40, 10, C_WHITE), "stopped: octave shift readout");

        composer_set_playing(&c, 1);
        render_only(&c);
        check(has_colour(192, 5, 8, 10, C_GREEN), "playing: green play triangle");
        check(has_colour(204, 5, 32, 10, C_GREEN), "playing: PLAY word drawn");
        check(!has_colour(192, 5, 44, 10, C_GREY), "playing: transport not grey");

        /* The shift spells OCT so the leading letter cannot be read as a digit,
           and the longest value ("OCT-3") still ends clear of the icon. */
        composer_button(&c, BTN_OCT_DOWN, 1, 0);
        composer_button(&c, BTN_OCT_DOWN, 1, 0);
        composer_button(&c, BTN_OCT_DOWN, 1, 0);
        check(c.octave == -3, "octave shifted to -3");
        render_only(&c);
        check(has_colour(144, 5, 40, 10, C_WHITE), "octave -3 still drawn");
        check(!has_colour(184, 5, 8, 10, C_WHITE), "octave field clears the icon");

        /* EDIT held paints its chip in the bar, as the grid title bar does. */
        composer_button(&c, BTN_EDIT, 1, 0);
        render_only(&c);
        check(has_colour(114, 4, 22, 12, C_ORANGE), "EDIT held: orange chip");
        check(has_colour(117, 8, 16, 5, C_BLACK), "EDIT held: chip label");
        composer_button(&c, BTN_EDIT, 0, 0);
        render_only(&c);
        check(!has_colour(114, 4, 22, 12, C_ORANGE), "EDIT released: chip gone");

        composer_set_playing(&c, 0);
    }

    /* Dirty-rect merging keeps the union of both rectangles: moving an origin
       left or up must grow the rect, not shrink its far edge. */
    {
        canvas_t cv;
        const canvas_rect_t *r;
        canvas_init(&cv, g_pixels, 0);
        canvas_fill_rect(&cv, 10, 10, 10, 10, canvas_palette[C_WHITE]);
        canvas_fill_rect(&cv, 5, 10, 10, 10, canvas_palette[C_WHITE]); /* leftward only */
        r = canvas_dirty_rect(&cv, 0);
        check(canvas_dirty_count(&cv) == 1, "leftward merge: one rect");
        check(r && r->x == 5 && r->y == 10 && r->w == 15 && r->h == 10,
              "leftward merge covers both rects (5,10,15,10)");
        canvas_init(&cv, g_pixels, 0);
        canvas_fill_rect(&cv, 10, 10, 10, 10, canvas_palette[C_WHITE]);
        canvas_fill_rect(&cv, 10, 5, 10, 10, canvas_palette[C_WHITE]); /* upward only */
        r = canvas_dirty_rect(&cv, 0);
        check(r && r->x == 10 && r->y == 5 && r->w == 10 && r->h == 15,
              "upward merge covers both rects (10,5,10,15)");
    }

    /* A long form scrolls the section strip and the pattern lanes so the
       selection stays visible instead of disappearing past the last slot. */
    {
        bax_song_t big;
        bax_song_init(&big);
        if (edit_new_song(&big) == EDIT_OK && edit_song_make_sectional(&big) == EDIT_OK &&
            big.form_count > 0) {
            size_t f = 0;
            int k;
            for (k = 1; k < 5; k++) {          /* five tiles in the mel lane */
                size_t pi = 0;
                int pc = edit_section_role_pattern_count(&big, 0, 0);
                if (edit_pattern_new(&big, &pi) != EDIT_OK) break;
                if (edit_section_insert_pattern(&big, 0, 0, (size_t)pc, pi) != EDIT_OK) break;
            }
            for (k = 0; k < 6; k++) {          /* seven sections in the form */
                size_t ndx = 0;
                if (edit_section_new(&big, &ndx) != EDIT_OK) break;
                if (edit_form_insert(&big, f, big.forms[f].section_count, ndx) != EDIT_OK) break;
            }
            if (big.section_count >= 7 && edit_section_role_pattern_count(&big, 0, 0) >= 5) {
                composer_t cb;
                composer_init(&cb, &big);
                cb.form_cursor = 0;
                cb.sec_cursor = (int16_t)(big.forms[f].section_count - 1);
                cb.role_cursor = 0;
                cb.sec_pat = (int16_t)(edit_section_role_pattern_count(&big, 0, 0) - 1);
                render_only(&cb);
                /* The selected section tile paints its CH1 background in the
                   strip band, and the selected pattern slot its CH3 background
                   in the mel lane (x >= 48 keeps the role chip out of it). */
                check(has_colour(4, 36, CANVAS_W - 8, 22, C_CH1),
                      "section strip scrolls to the selected section");
                /* Back to the first section, whose mel lane holds the tiles. */
                cb.sec_cursor = 0;
                render_only(&cb);
                check(has_colour(48, 66, CANVAS_W - 52, 18, C_CH3),
                      "pattern lane scrolls to the selected pattern");
            }
            bax_song_free(&big);
        }
    }

    bax_song_free(&song);
    bax_song_free(&ss);

    printf(g_fail ? "FAIL\n" : "PASS\n");
    return g_fail ? 1 : 0;
}