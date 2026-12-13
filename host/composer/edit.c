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

#include "edit.h"
#include "steps.h"
#include "bax_libc.h"
#include "bax_rt.h"

/* ------------------------------------------------------------------------ */
/* Status text                                                               */
/* ------------------------------------------------------------------------ */

static const char *const k_status_text[EDIT_STATUS_COUNT] = {
    "",                              /* EDIT_OK */
    "OUT OF MEMORY",                 /* EDIT_NOMEM */
    "VALUE OUT OF RANGE",            /* EDIT_RANGE */
    "NOT FOUND",                     /* EDIT_NOT_FOUND */
    "NOT FOR THIS VOICE",            /* EDIT_WRONG_VOICE */
    "PATTERN USES REPEAT OR GROUP",  /* EDIT_PAT_SYNTAX */
    "PATTERN TOKEN NOT EDITABLE",    /* EDIT_PAT_TOKEN */
    "INSIDE A LONGER NOTE",          /* EDIT_INSIDE_NOTE */
    "WOULD COVER NEXT NOTE",         /* EDIT_OVERLAP */
    "STEP IS NOT A NOTE",            /* EDIT_NOT_NOTE */
    "TILE USES A REPEAT",            /* EDIT_SEQ_REPEAT */
    "CHANNEL USES ROLE OR FORM",     /* EDIT_CHANNEL_ROLE */
    "CHANNEL USES PAT NOT SEQ",      /* EDIT_CHANNEL_PAT */
    "CHANNEL HAS SEVERAL SEQS",      /* EDIT_CHANNEL_MULTI */
    "SEQ REFERENCE HAS MODIFIERS",   /* EDIT_CHANNEL_MODS */
    "CHANNEL HAS NO SEQUENCE",       /* EDIT_NO_SEQUENCE */
    "SCALE NOT EDITABLE HERE",       /* EDIT_SCALE_UNKNOWN */
    "EFFECT PARAMS NOT EDITABLE",    /* EDIT_EFFECT_PARAMS */
    "NOT A STRUCTURED SONG",         /* EDIT_NOT_SECTIONAL */
    "SECTION HAS NON-DEFAULT ROLES", /* EDIT_SECTION_SHAPE */
    "FORM MODIFIERS NOT EDITABLE",   /* EDIT_FORM_MODS */
    "SONG HAS NO FORM",              /* EDIT_NO_FORM */
    "SONG HAS NO SECTIONS",          /* EDIT_NO_SECTION */
    "NAME: A-Z 0-9 _ ONLY",          /* EDIT_NAME_SHAPE */
    "NAME ALREADY IN USE",           /* EDIT_NAME_TAKEN */
    "SECTION STILL IN A FORM",       /* EDIT_SECTION_USED */
    "INSTRUMENT IS IN USE",          /* EDIT_INST_IN_USE */
    "NAME TOO LONG FOR inst( )",     /* EDIT_NAME_LONG */
};

const char *edit_status_text(edit_status_t status) {
    if ((unsigned)status >= (unsigned)EDIT_STATUS_COUNT) return "";
    return k_status_text[status];
}

/* ------------------------------------------------------------------------ */
/* Small helpers                                                             */
/* ------------------------------------------------------------------------ */

static int clampi(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static bool valid_channel(int ch) {
    return ch >= 0 && ch < BAX_MAX_CHANNELS;
}

static bool is_ident(const char *s) {
    if (!s || !*s) return false;
    for (; *s; s++) {
        if (!(bax_isalnum((unsigned char)*s) || *s == '_')) return false;
    }
    return true;
}

static void copy_str(char *dst, size_t cap, const char *src) {
    size_t i = 0;
    while (i + 1 < cap && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

/* Defined with the pattern editor below; an instrument rename uses the same
 * language rules and needs to drop a pattern's captured raw RHS. */
static bool pattern_name_ok(const char *name);
static void pat_touch(bax_pattern_t *pat);

/* ------------------------------------------------------------------------ */
/* Song                                                                      */
/* ------------------------------------------------------------------------ */

edit_status_t edit_set_bpm(bax_song_t *song, int bpm) {
    if (bpm < EDIT_BPM_MIN || bpm > EDIT_BPM_MAX) return EDIT_RANGE;
    song->bpm = bpm;
    return EDIT_OK;
}

edit_status_t edit_adjust_bpm(bax_song_t *song, int delta) {
    int cur = song->bpm > 0 ? song->bpm : 120;
    song->bpm = clampi(cur + delta, EDIT_BPM_MIN, EDIT_BPM_MAX);
    return EDIT_OK;
}

edit_status_t edit_set_steps_per_bar(bax_song_t *song, int spb) {
    if (spb < EDIT_SPB_MIN || spb > EDIT_SPB_MAX) return EDIT_RANGE;
    song->steps_per_bar = spb;
    return EDIT_OK;
}

edit_status_t edit_adjust_steps_per_bar(bax_song_t *song, int delta) {
    int cur = song->steps_per_bar > 0 ? song->steps_per_bar : 16;
    song->steps_per_bar = clampi(cur + delta, EDIT_SPB_MIN, EDIT_SPB_MAX);
    return EDIT_OK;
}

/* Roots and modes the `beatbax verify` oracle accepts (checked when the page was
 * written, and again by tools/test-composer.py on every `make test-composer`). */
const char *const edit_scale_root_names[EDIT_SCALE_ROOTS] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};
const char *const edit_scale_mode_names[EDIT_SCALE_MODES] = {
    "major", "minor", "dorian", "phrygian", "lydian", "mixolydian", "locrian", "blues", "chromatic"
};

static int find_name(const char *const *names, int count, const char *s) {
    for (int i = 0; i < count; i++) {
        if (strcmp(names[i], s) == 0) return i;
    }
    return -1;
}

edit_status_t edit_scale_get(const bax_song_t *song, int *root_idx, int *mode_idx) {
    if (song->scale_root[0] == '\0') {
        *root_idx = -1;
        *mode_idx = 0;
        return EDIT_OK;
    }
    int r = find_name(edit_scale_root_names, EDIT_SCALE_ROOTS, song->scale_root);
    int m = find_name(edit_scale_mode_names, EDIT_SCALE_MODES, song->scale_mode);
    if (r < 0 || m < 0) return EDIT_SCALE_UNKNOWN;
    *root_idx = r;
    *mode_idx = m;
    return EDIT_OK;
}

edit_status_t edit_scale_set(bax_song_t *song, int root_idx, int mode_idx) {
    if (root_idx < -1 || root_idx >= EDIT_SCALE_ROOTS) return EDIT_RANGE;
    if (root_idx == -1) {
        song->scale_root[0] = '\0';
        song->scale_mode[0] = '\0';
        song->scale_warn = false;
        return EDIT_OK;
    }
    if (mode_idx < 0 || mode_idx >= EDIT_SCALE_MODES) return EDIT_RANGE;
    copy_str(song->scale_root, sizeof(song->scale_root), edit_scale_root_names[root_idx]);
    copy_str(song->scale_mode, sizeof(song->scale_mode), edit_scale_mode_names[mode_idx]);
    return EDIT_OK;
}

edit_status_t edit_scale_adjust_root(bax_song_t *song, int delta) {
    int r, m;
    edit_status_t st = edit_scale_get(song, &r, &m);
    if (st != EDIT_OK) return st;
    int nr = clampi(r + delta, -1, EDIT_SCALE_ROOTS - 1);
    return edit_scale_set(song, nr, m);
}

edit_status_t edit_scale_adjust_mode(bax_song_t *song, int delta) {
    int r, m;
    edit_status_t st = edit_scale_get(song, &r, &m);
    if (st != EDIT_OK) return st;
    if (r < 0) r = 0; /* turning the mode with no scale set starts a C scale */
    return edit_scale_set(song, r, clampi(m + delta, 0, EDIT_SCALE_MODES - 1));
}

/* ------------------------------------------------------------------------ */
/* Instruments                                                               */
/* ------------------------------------------------------------------------ */

const int32_t edit_duty_values[EDIT_DUTY_COUNT] = { 12500, 25000, 50000, 75000 };
static const int k_wave_vol_list[4] = { 0, 25, 50, 100 };

const char *const edit_wave_preset_names[EDIT_WAVE_PRESETS] = {
    "PULSE 12", "PULSE 25", "SQUARE", "PULSE 75", "SAW", "TRIANGLE",
    "SINE", "BUZZ", "ORGAN", "HARMONIC", "METAL"
};

/* The 11 default waves of hUGETracker (public domain), in its bank order.
 * Applying one writes the full 32-sample wave RAM. */
static const uint8_t k_huge_waves[EDIT_WAVE_PRESETS][32] = {
    { 0x0,0x0,0x0,0x0,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,
      0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf },
    { 0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,
      0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf },
    { 0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,
      0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf },
    { 0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,
      0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0xf,0xf,0xf,0xf,0xf,0xf,0xf,0xf },
    { 0x0,0x0,0x0,0x1,0x1,0x2,0x2,0x3,0x3,0x4,0x4,0x5,0x5,0x6,0x6,0x7,
      0x7,0x8,0x8,0x9,0x9,0xa,0xa,0xb,0xb,0xc,0xc,0xd,0xd,0xe,0xe,0xf },
    { 0xf,0xe,0xd,0xc,0xb,0xa,0x9,0x8,0x7,0x6,0x5,0x4,0x3,0x2,0x1,0x0,
      0x1,0x2,0x3,0x4,0x5,0x6,0x7,0x8,0x9,0xa,0xb,0xc,0xd,0xe,0xf,0xf },
    { 0x7,0xa,0xc,0xd,0xd,0xb,0x7,0x5,0x2,0x1,0x1,0x3,0x6,0x8,0xb,0xd,
      0xd,0xc,0x9,0x7,0x4,0x1,0x0,0x1,0x4,0x7,0x9,0xc,0xd,0xd,0xb,0x8 },
    { 0x0,0xf,0x0,0xf,0x0,0xf,0x0,0xf,0x0,0xf,0x0,0xf,0x0,0xf,0x0,0xf,
      0x0,0xf,0x0,0xf,0x0,0xf,0x0,0xf,0x0,0xf,0x0,0xf,0x0,0xf,0x0,0xf },
    { 0xf,0xe,0xf,0xc,0xf,0xa,0xf,0x8,0xf,0x6,0xf,0x4,0xf,0x2,0xf,0x0,
      0xf,0x2,0xf,0x4,0xf,0x6,0xf,0x8,0xf,0xa,0xf,0xc,0xf,0xe,0xf,0xf },
    { 0xf,0xe,0xd,0xd,0xc,0xc,0xb,0xb,0xa,0xa,0x9,0x9,0x8,0x8,0x7,0x7,
      0x8,0xa,0xb,0xd,0xf,0x1,0x2,0x4,0x5,0x7,0x8,0xa,0xb,0xd,0xe,0xe },
    { 0x8,0x4,0x1,0x1,0x6,0x1,0xe,0xd,0x5,0x7,0x4,0x7,0x5,0xa,0xa,0xd,
      0xc,0xe,0xa,0x3,0x1,0x7,0x7,0x9,0xd,0xd,0x2,0x0,0x0,0x3,0x4,0x7 }
};

static void wave_fill_preset(bax_gb_wave_t *w, int preset) {
    w->count = 32;
    if (preset < 0 || preset >= EDIT_WAVE_PRESETS) preset = 0;
    memcpy(w->samples, k_huge_waves[preset], 32);
}

static int list_index_i32(const int32_t *list, int n, int32_t v, int dflt) {
    int best = dflt;
    int32_t best_d = 0x7fffffff;
    for (int i = 0; i < n; i++) {
        int32_t d = list[i] > v ? list[i] - v : v - list[i];
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return best;
}

static bool has_env(const bax_instrument_t *in) {
    return in->type == BAX_VOICE_PULSE1 || in->type == BAX_VOICE_PULSE2 || in->type == BAX_VOICE_NOISE;
}

static void env_ensure(bax_instrument_t *in) {
    if (!in->env.present) {
        in->env.present = true;
        in->env.level = 15;
        in->env.direction = BAX_ENV_DIR_DOWN;
        in->env.period = 0;
    }
}

int edit_inst_get(const bax_song_t *song, size_t idx, edit_inst_param_t param, int arg) {
    if (idx >= song->instrument_count) return EDIT_NA;
    const bax_instrument_t *in = &song->instruments[idx];
    bool pulse = in->type == BAX_VOICE_PULSE1 || in->type == BAX_VOICE_PULSE2;
    switch (param) {
        case IP_DUTY: return pulse ? (int)in->duty_x1000 : EDIT_NA;
        case IP_VOL: return in->type == BAX_VOICE_WAVE ? in->wave_volume : in->vol;
        case IP_LENGTH: return in->length;
        case IP_ENV_LEVEL: return has_env(in) ? (in->env.present ? in->env.level : 15) : EDIT_NA;
        case IP_ENV_DIR: return has_env(in) ? (in->env.present ? (int)in->env.direction : (int)BAX_ENV_DIR_DOWN) : EDIT_NA;
        case IP_ENV_PERIOD: return has_env(in) ? (in->env.present ? in->env.period : 0) : EDIT_NA;
        case IP_WAVE_VOL: return in->type == BAX_VOICE_WAVE ? in->wave_volume : EDIT_NA;
        case IP_NOISE_WIDTH: return in->type == BAX_VOICE_NOISE ? (in->noise_width ? in->noise_width : 15) : EDIT_NA;
        case IP_WAVE_SAMPLE:
            if (in->type != BAX_VOICE_WAVE) return EDIT_NA;
            if (arg < 0 || arg >= 32) return EDIT_NA;
            return (size_t)arg < in->wave.count ? in->wave.samples[arg] : 0;
        case IP_SWEEP_PRESENT:
            return in->type == BAX_VOICE_PULSE1 ? (in->sweep.present ? 1 : 0) : EDIT_NA;
        case IP_SWEEP_TIME:
            return in->type == BAX_VOICE_PULSE1 ? (int)in->sweep.time : EDIT_NA;
        case IP_SWEEP_DIR:
            return in->type == BAX_VOICE_PULSE1 ? (int)in->sweep.direction : EDIT_NA;
        case IP_SWEEP_SHIFT:
            return in->type == BAX_VOICE_PULSE1 ? (int)in->sweep.shift : EDIT_NA;
        default: return EDIT_NA;
    }
}

edit_status_t edit_inst_adjust(bax_song_t *song, size_t idx, edit_inst_param_t param, int arg, int delta) {
    if (idx >= song->instrument_count) return EDIT_NOT_FOUND;
    bax_instrument_t *in = &song->instruments[idx];
    bool pulse = in->type == BAX_VOICE_PULSE1 || in->type == BAX_VOICE_PULSE2;
    switch (param) {
        case IP_DUTY: {
            if (!pulse) return EDIT_WRONG_VOICE;
            int i = in->duty_x1000 > 0 ? list_index_i32(edit_duty_values, EDIT_DUTY_COUNT, in->duty_x1000, 2) : 2;
            in->duty_x1000 = edit_duty_values[clampi(i + delta, 0, EDIT_DUTY_COUNT - 1)];
            return EDIT_OK;
        }
        case IP_VOL: {
            /* In BeatBax a wave instrument's level is its wave volume (0/25/50/100);
               `vol=0..15` on one is rejected, so route it there. */
            if (in->type == BAX_VOICE_WAVE) return edit_inst_adjust(song, idx, IP_WAVE_VOL, 0, delta);
            int cur = in->vol < 0 ? EDIT_VOL_MAX : in->vol;
            in->vol = clampi(cur + delta, 0, EDIT_VOL_MAX);
            return EDIT_OK;
        }
        case IP_LENGTH:
            in->length = clampi(in->length + delta, -1, EDIT_LENGTH_MAX);
            return EDIT_OK;
        case IP_ENV_LEVEL:
            if (!has_env(in)) return EDIT_WRONG_VOICE;
            env_ensure(in);
            in->env.level = (uint8_t)clampi((int)in->env.level + delta, 0, 15);
            return EDIT_OK;
        case IP_ENV_DIR:
            if (!has_env(in)) return EDIT_WRONG_VOICE;
            env_ensure(in);
            in->env.direction = (bax_env_direction_t)clampi((int)in->env.direction + delta, 0, 2);
            return EDIT_OK;
        case IP_ENV_PERIOD:
            if (!has_env(in)) return EDIT_WRONG_VOICE;
            env_ensure(in);
            in->env.period = (uint8_t)clampi((int)in->env.period + delta, 0, 7);
            return EDIT_OK;
        case IP_WAVE_VOL: {
            if (in->type != BAX_VOICE_WAVE) return EDIT_WRONG_VOICE;
            int i = 3;
            for (int k = 0; k < 4; k++) {
                if (k_wave_vol_list[k] == in->wave_volume) i = k;
            }
            in->wave_volume = (uint8_t)k_wave_vol_list[clampi(i + delta, 0, 3)];
            return EDIT_OK;
        }
        case IP_NOISE_WIDTH:
            if (in->type != BAX_VOICE_NOISE) return EDIT_WRONG_VOICE;
            if (delta > 0) in->noise_width = 15;
            else if (delta < 0) in->noise_width = 7;
            else if (in->noise_width == 0) in->noise_width = 15;
            return EDIT_OK;
        case IP_WAVE_SAMPLE:
            if (in->type != BAX_VOICE_WAVE) return EDIT_WRONG_VOICE;
            if (arg < 0 || arg >= 32) return EDIT_RANGE;
            if (in->wave.count == 0) wave_fill_preset(&in->wave, EDIT_WAVE_DEFAULT);
            if ((size_t)arg >= in->wave.count) {
                /* Extend a 16-sample wave to the full 32. The renderer wraps
                 * `samples[i % count]`, so duplicate to keep the same sound. */
                size_t old = in->wave.count;
                for (size_t i = old; i < 32; i++) in->wave.samples[i] = in->wave.samples[i % old];
                in->wave.count = 32;
            }
            in->wave.samples[arg] = (uint8_t)clampi((int)in->wave.samples[arg] + delta, 0, 15);
            return EDIT_OK;
        case IP_SWEEP_PRESENT:
            if (in->type != BAX_VOICE_PULSE1) return EDIT_WRONG_VOICE;
            if (delta > 0) in->sweep.present = true;
            else if (delta < 0) in->sweep.present = false;
            return EDIT_OK;
        case IP_SWEEP_TIME:
            if (in->type != BAX_VOICE_PULSE1) return EDIT_WRONG_VOICE;
            in->sweep.time = (uint8_t)clampi((int)in->sweep.time + delta, 0, 7);
            return EDIT_OK;
        case IP_SWEEP_DIR:
            if (in->type != BAX_VOICE_PULSE1) return EDIT_WRONG_VOICE;
            in->sweep.direction = (bax_sweep_direction_t)clampi((int)in->sweep.direction + delta, 0, 1);
            return EDIT_OK;
        case IP_SWEEP_SHIFT:
            if (in->type != BAX_VOICE_PULSE1) return EDIT_WRONG_VOICE;
            in->sweep.shift = (uint8_t)clampi((int)in->sweep.shift + delta, 0, 7);
            return EDIT_OK;
        default:
            return EDIT_RANGE;
    }
}

edit_status_t edit_inst_set_sweep(bax_song_t *song, size_t idx, int present,
                                  int time, int direction, int shift) {
    if (idx >= song->instrument_count) return EDIT_NOT_FOUND;
    bax_instrument_t *in = &song->instruments[idx];
    if (in->type != BAX_VOICE_PULSE1) return EDIT_WRONG_VOICE;
    in->sweep.present = present != 0;
    in->sweep.time = (uint8_t)clampi(time, 0, 7);
    in->sweep.direction = direction == BAX_SWEEP_DIR_DOWN ? BAX_SWEEP_DIR_DOWN : BAX_SWEEP_DIR_UP;
    in->sweep.shift = (uint8_t)clampi(shift, 0, 7);
    return EDIT_OK;
}

edit_status_t edit_inst_new_type(bax_song_t *song, bax_voice_type_t type, size_t *idx_out) {
    char name[BAX_MAX_NAME_LEN];
    bax_instrument_t *in;
    if (!song || song->instrument_count >= 255) return EDIT_NOMEM;
    if (type < BAX_VOICE_PULSE1 || type > BAX_VOICE_NOISE) return EDIT_RANGE;
    for (int n = 1; n < 10000; n++) {
        bax_snprintf(name, sizeof(name), "INST%d", n);
        if (!bax_song_find_instrument(song, name)) break;
    }
    in = bax_song_add_instrument(song, name, type);
    if (!in) return EDIT_NOMEM;
    if (type == BAX_VOICE_PULSE1 || type == BAX_VOICE_PULSE2) {
        in->duty_x1000 = 50000;
        /* A hardware envelope with a flat 15 level is a real constant volume:
         * BeatBax does not render the generic vol= field on pulse/noise. */
        in->env.present = true;
        in->env.level = 15;
        in->env.direction = BAX_ENV_DIR_FLAT;
        in->env.period = 0;
    } else if (type == BAX_VOICE_NOISE) {
        in->noise_width = 15;
        in->env.present = true;
        in->env.level = 15;
        in->env.direction = BAX_ENV_DIR_FLAT;
        in->env.period = 0;
    } else {
        wave_fill_preset(&in->wave, EDIT_WAVE_DEFAULT);
    }
    in->vol = -1;
    in->length = -1;
    if (idx_out) *idx_out = song->instrument_count - 1;
    return EDIT_OK;
}

edit_status_t edit_inst_new(bax_song_t *song, size_t *idx_out) {
    return edit_inst_new_type(song, BAX_VOICE_PULSE1, idx_out);
}

/* Does an `inst <name>` / bare hit token name this instrument? */
static bool inst_token_ref(const bax_pat_token_t *t, const char *name) {
    const char *p;
    size_t n;
    if (t->kind != BAX_TOKEN_INLINE_INST) return false;
    p = t->text;
    if (strncmp(p, "inst ", 5) == 0) return strcmp(p + 5, name) == 0;
    if (strncmp(p, "inst(", 5) == 0) {
        p += 5;
        n = strlen(name);
        return strncmp(p, name, n) == 0 && p[n] == ')';
    }
    return strcmp(p, name) == 0;
}

/* Does an auto-form `inst=a|b|c|d` list reference `name` exactly? */
static bool auto_form_ref(const char *list, const char *name) {
    const char *p = list;
    while (p && *p) {
        const char *end = p;
        size_t n;
        while (*end && *end != '|') end++;
        n = strlen(name);
        if ((size_t)(end - p) == n && strncmp(p, name, n) == 0) return true;
        p = *end == '|' ? end + 1 : end;
    }
    return false;
}

int edit_inst_in_use(const bax_song_t *song, size_t inst) {
    char name[BAX_MAX_NAME_LEN];
    int refs = 0;
    if (!song || inst >= song->instrument_count) return 0;
    copy_str(name, sizeof(name), song->instruments[inst].name);
    for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        if (strcmp(song->channels[ch].default_inst, name) == 0) refs++;
    }
    for (size_t i = 0; i < song->sequence_count; i++) {
        const bax_sequence_t *sq = &song->sequences[i];
        for (size_t j = 0; j < sq->item_count; j++) {
            if (strcmp(sq->items[j].inst_override, name) == 0) refs++;
        }
    }
    if (auto_form_ref(song->auto_form_inst, name)) refs++;
    for (size_t i = 0; i < song->pattern_count; i++) {
        const bax_pattern_t *pat = &song->patterns[i];
        for (size_t j = 0; j < pat->token_count; j++) {
            if (inst_token_ref(&pat->tokens[j], name)) refs++;
        }
    }
    return refs;
}

edit_status_t edit_inst_rename(bax_song_t *song, size_t inst, const char *name) {
    char old_name[BAX_MAX_NAME_LEN];
    if (!song || inst >= song->instrument_count) return EDIT_NOT_FOUND;
    if (!pattern_name_ok(name)) return EDIT_NAME_SHAPE;
    if (strcmp(song->instruments[inst].name, name) == 0) return EDIT_OK;
    if (bax_song_find_instrument(song, name)) return EDIT_NAME_TAKEN;
    copy_str(old_name, sizeof(old_name), song->instruments[inst].name);

    /* Every pattern that mentions the instrument must be rebuildable from its
     * tokens; otherwise clearing its raw RHS would drop repeats/groups. */
    for (size_t i = 0; i < song->pattern_count; i++) {
        bax_pattern_t *pat = &song->patterns[i];
        bool mentions = false;
        for (size_t j = 0; j < pat->token_count; j++) {
            if (inst_token_ref(&pat->tokens[j], old_name)) { mentions = true; break; }
        }
        if (!mentions) continue;
        {
            edit_status_t st = edit_pattern_editable(song, i);
            if (st != EDIT_OK) return st;
        }
    }
    /* `inst(<name>)` is the longest form a token can hold. Refuse a name that
     * cannot fit one before any reference is rewritten, so a rename never
     * leaves a truncated token behind. */
    if (strlen(name) + 6 > BAX_MAX_NAME_LEN - 1) {
        for (size_t i = 0; i < song->pattern_count; i++) {
            const bax_pattern_t *pat = &song->patterns[i];
            for (size_t j = 0; j < pat->token_count; j++) {
                const bax_pat_token_t *t = &pat->tokens[j];
                if (strncmp(t->text, "inst(", 5) == 0 && inst_token_ref(t, old_name))
                    return EDIT_NAME_LONG;
            }
        }
    }
    /* A sequence item's raw text is authoritative. Do not clear a repeat (`*N`)
     * that has no field to regenerate it from. */
    for (size_t i = 0; i < song->sequence_count; i++) {
        const bax_sequence_t *sq = &song->sequences[i];
        for (size_t j = 0; j < sq->item_count; j++) {
            if (strcmp(sq->items[j].inst_override, old_name) == 0 &&
                strchr(sq->items[j].raw, '*') != NULL)
                return EDIT_SEQ_REPEAT;
        }
    }

    copy_str(song->instruments[inst].name, sizeof(song->instruments[inst].name), name);
    for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        if (strcmp(song->channels[ch].default_inst, old_name) == 0)
            copy_str(song->channels[ch].default_inst,
                     sizeof(song->channels[ch].default_inst), name);
    }
    for (size_t i = 0; i < song->sequence_count; i++) {
        bax_sequence_t *sq = &song->sequences[i];
        for (size_t j = 0; j < sq->item_count; j++) {
            bax_seq_item_t *it = &sq->items[j];
            if (strcmp(it->inst_override, old_name) != 0) continue;
            copy_str(it->inst_override, sizeof(it->inst_override), name);
            it->raw[0] = '\0'; /* regenerate with :inst(<new>) */
        }
    }
    if (song->auto_form_inst[0] != '\0') {
        char out[BAX_MAX_STR_LEN];
        size_t o = 0;
        const char *p = song->auto_form_inst;
        while (*p && o + 1 < sizeof(out)) {
            const char *end = p;
            bool match;
            while (*end && *end != '|') end++;
            match = (strlen(old_name) == (size_t)(end - p) &&
                     strncmp(p, old_name, (size_t)(end - p)) == 0);
            if (match) {
                for (size_t k = 0; name[k] && o + 1 < sizeof(out); k++) out[o++] = name[k];
            } else {
                for (const char *q = p; q < end && o + 1 < sizeof(out); q++) out[o++] = *q;
            }
            if (*end == '|' && o + 1 < sizeof(out)) out[o++] = '|';
            p = *end == '|' ? end + 1 : end;
        }
        out[o] = '\0';
        copy_str(song->auto_form_inst, sizeof(song->auto_form_inst), out);
    }
    for (size_t i = 0; i < song->pattern_count; i++) {
        bax_pattern_t *pat = &song->patterns[i];
        bool touched = false;
        for (size_t j = 0; j < pat->token_count; j++) {
            bax_pat_token_t *t = &pat->tokens[j];
            if (!inst_token_ref(t, old_name)) continue;
            if (strncmp(t->text, "inst ", 5) == 0) {
                copy_str(t->text + 5, sizeof(t->text) - 5, name);
            } else if (strncmp(t->text, "inst(", 5) == 0) {
                char buf[BAX_MAX_NAME_LEN];
                bax_snprintf(buf, sizeof(buf), "inst(%s)", name);
                copy_str(t->text, sizeof(t->text), buf);
            } else {
                copy_str(t->text, sizeof(t->text), name);
            }
            touched = true;
        }
        if (touched) pat_touch(pat);
    }
    return EDIT_OK;
}

edit_status_t edit_inst_delete(bax_song_t *song, size_t inst) {
    if (!song || inst >= song->instrument_count) return EDIT_NOT_FOUND;
    if (edit_inst_in_use(song, inst) > 0) return EDIT_INST_IN_USE;
    for (size_t i = inst; i + 1 < song->instrument_count; i++)
        song->instruments[i] = song->instruments[i + 1];
    song->instrument_count--;
    memset(&song->instruments[song->instrument_count], 0, sizeof(bax_instrument_t));
    return EDIT_OK;
}

edit_status_t edit_inst_wave_preset(bax_song_t *song, size_t idx, int preset) {
    if (idx >= song->instrument_count) return EDIT_NOT_FOUND;
    bax_instrument_t *in = &song->instruments[idx];
    if (in->type != BAX_VOICE_WAVE) return EDIT_WRONG_VOICE;
    if (preset < 0 || preset >= EDIT_WAVE_PRESETS) return EDIT_RANGE;
    wave_fill_preset(&in->wave, preset);
    return EDIT_OK;
}

int edit_wave_preset_match(const bax_song_t *song, size_t idx) {
    if (idx >= song->instrument_count) return -1;
    const bax_instrument_t *in = &song->instruments[idx];
    if (in->type != BAX_VOICE_WAVE) return -1;
    for (int p = 0; p < EDIT_WAVE_PRESETS; p++) {
        bax_gb_wave_t w;
        wave_fill_preset(&w, p);
        if (w.count == in->wave.count &&
            memcmp(w.samples, in->wave.samples, in->wave.count) == 0)
            return p;
    }
    return -1;
}

uint8_t edit_wave_preset_sample(int preset, int i) {
    if (preset < 0 || preset >= EDIT_WAVE_PRESETS || i < 0 || i >= 32) return 0;
    return k_huge_waves[preset][i];
}

/* ------------------------------------------------------------------------ */
/* Effects                                                                   */
/* ------------------------------------------------------------------------ */

size_t edit_effect_count(const bax_song_t *song, bax_effect_type_t type) {
    size_t n = 0;
    for (size_t i = 0; i < song->effect_count; i++) {
        if (!song->effects[i].is_inline && song->effects[i].type == type) n++;
    }
    return n;
}

int edit_effect_nth(const bax_song_t *song, bax_effect_type_t type, size_t nth) {
    size_t n = 0;
    for (size_t i = 0; i < song->effect_count; i++) {
        if (!song->effects[i].is_inline && song->effects[i].type == type) {
            if (n == nth) return (int)i;
            n++;
        }
    }
    return -1;
}

/* Comma-separated expression fields, e.g. "vib:3,6,sine" -> {"3","6","sine"}. */
#define EXPR_FIELDS 6
#define EXPR_FIELD_LEN 16

typedef struct {
    char f[EXPR_FIELDS][EXPR_FIELD_LEN];
    int n;
} expr_t;

/* Returns false if the expression does not fit (too many/long fields). */
static bool expr_split(const char *body, expr_t *e) {
    e->n = 0;
    memset(e->f, 0, sizeof(e->f));
    size_t len = 0;
    e->n = 1;
    for (const char *p = body;; p++) {
        if (*p == ',' || *p == '\0') {
            e->f[e->n - 1][len] = '\0';
            if (*p == '\0') break;
            if (e->n >= EXPR_FIELDS) return false;
            e->n++;
            len = 0;
        } else {
            if (len + 1 >= EXPR_FIELD_LEN) return false;
            e->f[e->n - 1][len++] = *p;
        }
    }
    return true;
}

static void expr_join(const char *prefix, const expr_t *e, char *out, size_t cap) {
    size_t o = 0;
    for (const char *p = prefix; *p && o + 1 < cap; p++) out[o++] = *p;
    for (int i = 0; i < e->n; i++) {
        if (i > 0 && o + 1 < cap) out[o++] = ',';
        for (const char *p = e->f[i]; *p && o + 1 < cap; p++) out[o++] = *p;
    }
    out[o] = '\0';
}

static void expr_set_int(expr_t *e, int idx, int v, const char *const *defaults) {
    while (e->n <= idx) {
        copy_str(e->f[e->n], EXPR_FIELD_LEN, defaults[e->n]);
        e->n++;
    }
    bax_snprintf(e->f[idx], EXPR_FIELD_LEN, "%d", v);
}

static void expr_set_str(expr_t *e, int idx, const char *v, const char *const *defaults) {
    while (e->n <= idx) {
        copy_str(e->f[e->n], EXPR_FIELD_LEN, defaults[e->n]);
        e->n++;
    }
    copy_str(e->f[idx], EXPR_FIELD_LEN, v);
}

static edit_status_t effect_ref(bax_song_t *song, size_t eff, bax_effect_type_t type, bax_effect_t **out) {
    if (eff >= song->effect_count) return EDIT_NOT_FOUND;
    bax_effect_t *e = &song->effects[eff];
    if (e->is_inline || e->type != type) return EDIT_NOT_FOUND;
    *out = e;
    return EDIT_OK;
}

edit_status_t edit_effect_new(bax_song_t *song, bax_effect_type_t type, size_t *idx_out) {
    const char *base;
    const char *expr;
    switch (type) {
        case BAX_EFFECT_VIBRATO:    base = "vib";  expr = "vib:3,6,sine";    break;
        case BAX_EFFECT_ARPEGGIO:   base = "arp";  expr = "arp:4,7";         break;
        case BAX_EFFECT_PORTAMENTO: base = "port"; expr = "port:96";         break;
        case BAX_EFFECT_BEND:       base = "bend"; expr = "bend:+12,exp,0,1"; break;
        default: return EDIT_RANGE;
    }
    char name[BAX_MAX_NAME_LEN];
    for (int n = 1; n < 1000; n++) {
        bax_snprintf(name, sizeof(name), "%s%d", base, n);
        if (!bax_song_find_effect(song, name)) break;
    }
    bax_effect_t *e = bax_song_add_effect(song, name, type);
    if (!e) return EDIT_NOMEM;
    copy_str(e->raw_expr, sizeof(e->raw_expr), expr);
    switch (type) {
        case BAX_EFFECT_VIBRATO:
            e->params.vib.speed = 3;
            e->params.vib.depth = 6;
            copy_str(e->params.vib.waveform, sizeof(e->params.vib.waveform), "sine");
            break;
        case BAX_EFFECT_ARPEGGIO:
            e->params.arp.semi1 = 4;
            e->params.arp.semi2 = 7;
            e->params.arp.semi3 = 0;
            break;
        case BAX_EFFECT_PORTAMENTO:
            e->params.port.speed = 96;
            break;
        default: /* BEND: no parsed params (raw_expr only) */
            break;
    }
    if (idx_out) *idx_out = song->effect_count - 1;
    return EDIT_OK;
}

const char *const edit_vib_wave_names[EDIT_VIB_WAVES] = { "sine", "square", "triangle", "saw" };

static int vib_wave_index(const char *w) {
    if (w[0] == '\0' || strcmp(w, "sine") == 0) return 0;
    if (strcmp(w, "square") == 0) return 1;
    if (strcmp(w, "triangle") == 0 || strcmp(w, "tri") == 0) return 2;
    if (strcmp(w, "saw") == 0 || strcmp(w, "sawtooth") == 0) return 3;
    return -1;
}

int edit_vib_get(const bax_song_t *song, size_t eff, int which) {
    if (eff >= song->effect_count) return EDIT_NA;
    const bax_effect_t *e = &song->effects[eff];
    if (e->is_inline || e->type != BAX_EFFECT_VIBRATO) return EDIT_NA;
    switch (which) {
        case 0: return e->params.vib.speed;
        case 1: return e->params.vib.depth;
        case 2: {
            int w = vib_wave_index(e->params.vib.waveform);
            return w < 0 ? EDIT_NA : w;
        }
        default: return EDIT_NA;
    }
}

edit_status_t edit_vib_adjust(bax_song_t *song, size_t eff, int which, int delta) {
    bax_effect_t *e;
    edit_status_t st = effect_ref(song, eff, BAX_EFFECT_VIBRATO, &e);
    if (st != EDIT_OK) return st;
    if (strncmp(e->raw_expr, "vib:", 4) != 0) return EDIT_EFFECT_PARAMS;
    expr_t x;
    if (!expr_split(e->raw_expr + 4, &x)) return EDIT_EFFECT_PARAMS;
    static const char *const defaults[EXPR_FIELDS] = { "3", "6", "sine", "", "", "" };
    char out[BAX_MAX_STR_LEN];
    if (which == 0) {
        int v = clampi(e->params.vib.speed + delta, 0, 15);
        expr_set_int(&x, 0, v, defaults);
        e->params.vib.speed = v;
    } else if (which == 1) {
        int cur = (x.n > 1 && x.f[1][0] != '\0') ? e->params.vib.depth : 6;
        int v = clampi(cur + delta, 1, 15);
        expr_set_int(&x, 1, v, defaults);
        e->params.vib.depth = v;
    } else if (which == 2) {
        int cur = vib_wave_index(e->params.vib.waveform);
        if (cur < 0) return EDIT_EFFECT_PARAMS;
        int v = clampi(cur + delta, 0, EDIT_VIB_WAVES - 1);
        expr_set_str(&x, 2, edit_vib_wave_names[v], defaults);
        copy_str(e->params.vib.waveform, sizeof(e->params.vib.waveform), edit_vib_wave_names[v]);
    } else {
        return EDIT_RANGE;
    }
    expr_join("vib:", &x, out, sizeof(out));
    copy_str(e->raw_expr, sizeof(e->raw_expr), out);
    return EDIT_OK;
}

int edit_arp_get(const bax_song_t *song, size_t eff, int which) {
    if (eff >= song->effect_count) return EDIT_NA;
    const bax_effect_t *e = &song->effects[eff];
    if (e->is_inline || e->type != BAX_EFFECT_ARPEGGIO) return EDIT_NA;
    switch (which) {
        case 0: return e->params.arp.semi1;
        case 1: return e->params.arp.semi2;
        case 2: return e->params.arp.semi3;
        default: return EDIT_NA;
    }
}

edit_status_t edit_arp_adjust(bax_song_t *song, size_t eff, int which, int delta) {
    bax_effect_t *e;
    edit_status_t st = effect_ref(song, eff, BAX_EFFECT_ARPEGGIO, &e);
    if (st != EDIT_OK) return st;
    if (which < 0 || which > 2) return EDIT_RANGE;
    if (strncmp(e->raw_expr, "arp:", 4) != 0) return EDIT_EFFECT_PARAMS;
    expr_t x;
    if (!expr_split(e->raw_expr + 4, &x) || x.n > 3) return EDIT_EFFECT_PARAMS;
    static const char *const defaults[EXPR_FIELDS] = { "4", "7", "10", "", "", "" };
    int *slot = which == 0 ? &e->params.arp.semi1 : (which == 1 ? &e->params.arp.semi2 : &e->params.arp.semi3);
    int v = clampi(*slot + delta, 0, 24);
    if (which == 2 && v == 0) {
        if (x.n == 3) x.n = 2; /* third semitone off: drop the field */
    } else {
        expr_set_int(&x, which, v, defaults);
    }
    *slot = v;
    if (which == 1 && x.n < 2) x.n = 2;
    char out[BAX_MAX_STR_LEN];
    expr_join("arp:", &x, out, sizeof(out));
    copy_str(e->raw_expr, sizeof(e->raw_expr), out);
    return EDIT_OK;
}

/* ------------------------------------------------------------------------ */
/* Patterns                                                                  */
/* ------------------------------------------------------------------------ */

/* Mirror of write_pattern()'s token branch (song_write.c). */
static void fmt_token(const bax_pat_token_t *t, char *buf, size_t cap) {
    switch (t->kind) {
        case BAX_TOKEN_REST:
            copy_str(buf, cap, ".");
            break;
        case BAX_TOKEN_HOLD:
            copy_str(buf, cap, "-");
            break;
        case BAX_TOKEN_INLINE_VOL:
        case BAX_TOKEN_INLINE_INST:
            copy_str(buf, cap, t->text);
            break;
        default:
            if (t->effect_name[0] != '\0' && t->duration > 1) {
                bax_snprintf(buf, cap, "%s<%s>:%d", t->text, t->effect_name, t->duration);
            } else if (t->effect_name[0] != '\0') {
                bax_snprintf(buf, cap, "%s<%s>", t->text, t->effect_name);
            } else if (t->duration > 1) {
                bax_snprintf(buf, cap, "%s:%d", t->text, t->duration);
            } else {
                copy_str(buf, cap, t->text);
            }
    }
}

static bool is_inst_switch(const char *text) {
    return strncmp(text, "inst ", 5) == 0 || strncmp(text, "inst(", 5) == 0;
}

/* Token the grid can represent and the writer reproduces exactly. */
static bool token_ok(const bax_pat_token_t *t) {
    switch (t->kind) {
        case BAX_TOKEN_REST:
        case BAX_TOKEN_HOLD:
            return true;
        case BAX_TOKEN_INLINE_VOL:
            return strncmp(t->text, "vol:", 4) == 0;
        case BAX_TOKEN_INLINE_INST:
            if (is_inst_switch(t->text)) return true;
            return is_ident(t->text) && t->effect_name[0] == '\0' && t->duration <= 1;
        case BAX_TOKEN_NOTE: {
            int midi;
            if (!steps_parse_note(t->text, &midi)) return false;
            if (steps_midi_from(t->semitone, t->octave) != midi) return false;
            return t->duration >= 1;
        }
        default:
            return false;
    }
}

edit_status_t edit_pattern_editable(const bax_song_t *song, size_t pat_idx) {
    if (pat_idx >= song->pattern_count) return EDIT_NOT_FOUND;
    const bax_pattern_t *pat = &song->patterns[pat_idx];
    for (size_t i = 0; i < pat->token_count; i++) {
        if (!token_ok(&pat->tokens[i])) return EDIT_PAT_TOKEN;
    }
    if (pat->rhs && pat->rhs[0] != '\0') {
        /* The raw RHS is authoritative. The grid may only edit a pattern whose
         * tokens regenerate that RHS exactly; otherwise editing would drop
         * repeats, groups or modifiers (never simplify a song silently). */
        const char *p = pat->rhs;
        char buf[BAX_MAX_NAME_LEN * 2 + 24];
        for (size_t i = 0; i < pat->token_count; i++) {
            if (i > 0) {
                if (*p != ' ') return EDIT_PAT_SYNTAX;
                p++;
            }
            fmt_token(&pat->tokens[i], buf, sizeof(buf));
            size_t n = strlen(buf);
            if (strncmp(p, buf, n) != 0) return EDIT_PAT_SYNTAX;
            p += n;
        }
        if (*p != '\0') return EDIT_PAT_SYNTAX;
    }
    return EDIT_OK;
}

static bax_pattern_t *pat_ready(bax_song_t *song, size_t pat_idx, edit_status_t *st) {
    *st = edit_pattern_editable(song, pat_idx);
    if (*st != EDIT_OK) return NULL;
    return &song->patterns[pat_idx];
}

static bool tok_reserve(bax_pattern_t *pat, size_t extra) {
    size_t need = pat->token_count + extra;
    if (need <= pat->token_capacity) return true;
    size_t cap = pat->token_capacity ? pat->token_capacity : 16;
    while (cap < need) cap *= 2;
    bax_pat_token_t *n = (bax_pat_token_t *)bax_realloc(pat->tokens, cap * sizeof(bax_pat_token_t));
    if (!n) return false;
    pat->tokens = n;
    pat->token_capacity = cap;
    return true;
}

static void tok_insert_gap(bax_pattern_t *pat, size_t idx, size_t count) {
    for (size_t i = pat->token_count; i > idx; i--) {
        pat->tokens[i - 1 + count] = pat->tokens[i - 1];
    }
    pat->token_count += count;
}

static void tok_remove(bax_pattern_t *pat, size_t idx) {
    for (size_t i = idx; i + 1 < pat->token_count; i++) {
        pat->tokens[i] = pat->tokens[i + 1];
    }
    pat->token_count--;
}

/* The tokens now differ from the stored RHS: drop it so the writer regenerates
 * the line from tokens (the parser re-captures an identical RHS on re-parse). */
static void pat_touch(bax_pattern_t *pat) {
    if (pat->rhs) {
        bax_free(pat->rhs);
        pat->rhs = NULL;
    }
}

static void make_rest(bax_pat_token_t *t) {
    memset(t, 0, sizeof(*t));
    t->kind = BAX_TOKEN_REST;
    t->text[0] = '.';
    t->duration = 1;
    t->semitone = -1;
    t->octave = -1;
}

static void make_hold(bax_pat_token_t *t) {
    make_rest(t);
    t->kind = BAX_TOKEN_HOLD;
    t->text[0] = '-';
}

static void make_note(bax_pat_token_t *t, int midi, int duration) {
    memset(t, 0, sizeof(*t));
    t->kind = BAX_TOKEN_NOTE;
    steps_midi_name(midi, t->text);
    t->semitone = midi % 12;
    t->octave = midi / 12 - 1;
    t->duration = duration;
}

typedef struct {
    size_t tok;   /* token index at `step` (or token_count at the end) */
    size_t head;  /* first step of that token */
    size_t span;  /* steps it covers */
    size_t total; /* total steps in the pattern */
    int found;
    int inside;   /* `step` is a continuation step of a longer note */
} loc_t;

static void locate(const bax_pattern_t *pat, size_t step, loc_t *l) {
    size_t s = 0;
    l->found = 0;
    l->inside = 0;
    l->tok = pat->token_count;
    l->head = 0;
    l->span = 0;
    for (size_t i = 0; i < pat->token_count; i++) {
        size_t adv = steps_token_advance(&pat->tokens[i]);
        if (adv == 0) continue;
        if (!l->found && step < s + adv) {
            l->found = 1;
            l->tok = i;
            l->head = s;
            l->span = adv;
            l->inside = step > s;
        }
        s += adv;
    }
    l->total = s;
}

/*
 * Replace the cell at `step` with `nt`, which covers `new_span` steps. A shorter
 * replacement pads with rests so later steps do not move. A longer one absorbs
 * following rests/holds and refuses to cover a note or hit. Writing exactly at
 * the end of the pattern appends.
 */
static edit_status_t put_token(bax_song_t *song, size_t pat_idx, size_t step,
                               const bax_pat_token_t *nt, size_t new_span) {
    edit_status_t st;
    bax_pattern_t *pat = pat_ready(song, pat_idx, &st);
    if (!pat) return st;
    loc_t l;
    locate(pat, step, &l);
    if (step > l.total) return EDIT_RANGE;

    if (step == l.total) {
        if (l.total + new_span > EDIT_PAT_MAX_STEPS) return EDIT_RANGE;
        if (!tok_reserve(pat, 1)) return EDIT_NOMEM;
        pat->tokens[pat->token_count++] = *nt;
        pat_touch(pat);
        return EDIT_OK;
    }
    if (l.inside) return EDIT_INSIDE_NOTE;

    size_t old_span = l.span;
    if (new_span <= old_span) {
        size_t extra = old_span - new_span;
        if (!tok_reserve(pat, extra)) return EDIT_NOMEM;
        pat->tokens[l.tok] = *nt;
        if (extra > 0) {
            tok_insert_gap(pat, l.tok + 1, extra);
            for (size_t k = 0; k < extra; k++) make_rest(&pat->tokens[l.tok + 1 + k]);
        }
        pat_touch(pat);
        return EDIT_OK;
    }

    size_t need = new_span - old_span;
    size_t result_len = l.total > l.head + new_span ? l.total : l.head + new_span;
    if (result_len > EDIT_PAT_MAX_STEPS) return EDIT_RANGE;
    size_t k = 0;
    for (size_t j = l.tok + 1; j < pat->token_count && k < need; j++) {
        if (steps_token_advance(&pat->tokens[j]) == 0) continue;
        if (pat->tokens[j].kind != BAX_TOKEN_REST && pat->tokens[j].kind != BAX_TOKEN_HOLD) {
            return EDIT_OVERLAP;
        }
        k++;
    }
    pat->tokens[l.tok] = *nt;
    for (size_t r = 0; r < need; r++) {
        size_t j = l.tok + 1;
        while (j < pat->token_count && steps_token_advance(&pat->tokens[j]) == 0) j++;
        if (j >= pat->token_count) break;
        tok_remove(pat, j);
    }
    pat_touch(pat);
    return EDIT_OK;
}

edit_status_t edit_pattern_new(bax_song_t *song, size_t *idx_out) {
    char name[BAX_MAX_NAME_LEN];
    for (int n = (int)song->pattern_count + 1; n < 10000; n++) {
        bax_snprintf(name, sizeof(name), "p%d", n);
        if (!bax_song_find_pattern(song, name)) break;
    }
    bax_pattern_t *pat = bax_song_add_pattern(song, name);
    if (!pat) return EDIT_NOMEM;
    size_t idx = song->pattern_count - 1;
    if (!tok_reserve(pat, EDIT_PAT_DEFAULT_STEPS)) {
        /* The empty pattern stays; it is valid, just empty. */
        if (idx_out) *idx_out = idx;
        return EDIT_NOMEM;
    }
    for (size_t i = 0; i < EDIT_PAT_DEFAULT_STEPS; i++) make_rest(&pat->tokens[i]);
    pat->token_count = EDIT_PAT_DEFAULT_STEPS;
    if (idx_out) *idx_out = idx;
    return EDIT_OK;
}

edit_status_t edit_pattern_discard(bax_song_t *song, size_t pat) {
    bax_pattern_t *p;
    if (!song || pat >= song->pattern_count) return EDIT_NOT_FOUND;
    if (pat != song->pattern_count - 1) return EDIT_RANGE;
    p = &song->patterns[pat];
    if (p->tokens) bax_free(p->tokens);
    if (p->rhs) bax_free(p->rhs);
    memset(p, 0, sizeof(*p));
    song->pattern_count--;
    return EDIT_OK;
}

edit_status_t edit_pattern_resize(bax_song_t *song, size_t pat_idx, size_t steps) {
    edit_status_t st;
    bax_pattern_t *pat = pat_ready(song, pat_idx, &st);
    if (!pat) return st;
    if (steps < 1 || steps > EDIT_PAT_MAX_STEPS) return EDIT_RANGE;
    size_t total = steps_pattern_length(pat);
    if (steps == total) return EDIT_OK;
    if (steps > total) {
        size_t extra = steps - total;
        if (!tok_reserve(pat, extra)) return EDIT_NOMEM;
        for (size_t i = 0; i < extra; i++) make_rest(&pat->tokens[pat->token_count++]);
        pat_touch(pat);
        return EDIT_OK;
    }
    loc_t l;
    locate(pat, steps, &l);
    if (l.inside) return EDIT_INSIDE_NOTE;
    size_t cut = l.tok;
    while (cut > 0 && steps_token_advance(&pat->tokens[cut - 1]) == 0) cut--;
    pat->token_count = cut;
    pat_touch(pat);
    return EDIT_OK;
}

/* Head token at `step`, or an error. */
static edit_status_t head_at(bax_song_t *song, size_t pat_idx, size_t step, loc_t *l) {
    edit_status_t st;
    bax_pattern_t *pat = pat_ready(song, pat_idx, &st);
    if (!pat) return st;
    locate(pat, step, l);
    if (!l->found) return EDIT_RANGE;
    if (l->inside) return EDIT_INSIDE_NOTE;
    return EDIT_OK;
}

edit_status_t edit_pattern_set_note(bax_song_t *song, size_t pat_idx, size_t step, int midi) {
    if (midi < STEPS_MIDI_MIN || midi > STEPS_MIDI_MAX) return EDIT_RANGE;
    bax_pat_token_t nt;
    loc_t l;
    edit_status_t st = head_at(song, pat_idx, step, &l);
    if (st == EDIT_OK) {
        const bax_pat_token_t *old = &song->patterns[pat_idx].tokens[l.tok];
        if (old->kind == BAX_TOKEN_NOTE) {
            nt = *old; /* keeps duration and effect */
            steps_midi_name(midi, nt.text);
            nt.semitone = midi % 12;
            nt.octave = midi / 12 - 1;
            return put_token(song, pat_idx, step, &nt, l.span);
        }
    } else if (st != EDIT_RANGE) {
        return st;
    }
    make_note(&nt, midi, 1);
    return put_token(song, pat_idx, step, &nt, 1);
}

edit_status_t edit_pattern_set_rest(bax_song_t *song, size_t pat_idx, size_t step) {
    bax_pat_token_t nt;
    make_rest(&nt);
    return put_token(song, pat_idx, step, &nt, 1);
}

edit_status_t edit_pattern_set_hold(bax_song_t *song, size_t pat_idx, size_t step) {
    bax_pat_token_t nt;
    make_hold(&nt);
    return put_token(song, pat_idx, step, &nt, 1);
}

edit_status_t edit_pattern_set_hit(bax_song_t *song, size_t pat_idx, size_t step, const char *name) {
    if (!is_ident(name) || strlen(name) >= BAX_MAX_NAME_LEN) return EDIT_RANGE;
    /* A name such as "e1" would be read back as a note, not a hit. */
    if (steps_parse_note(name, NULL)) return EDIT_RANGE;
    if (!bax_song_find_instrument(song, name)) return EDIT_NOT_FOUND;
    bax_pat_token_t nt;
    memset(&nt, 0, sizeof(nt));
    nt.kind = BAX_TOKEN_INLINE_INST;
    copy_str(nt.text, sizeof(nt.text), name);
    nt.semitone = -1;
    nt.octave = -1;
    nt.duration = 1;
    return put_token(song, pat_idx, step, &nt, 1);
}

edit_status_t edit_pattern_set_duration(bax_song_t *song, size_t pat_idx, size_t step, int duration) {
    if (duration < 1 || duration > EDIT_NOTE_MAX_DURATION) return EDIT_RANGE;
    loc_t l;
    edit_status_t st = head_at(song, pat_idx, step, &l);
    if (st != EDIT_OK) return st;
    bax_pat_token_t nt = song->patterns[pat_idx].tokens[l.tok];
    if (nt.kind != BAX_TOKEN_NOTE) return EDIT_NOT_NOTE;
    nt.duration = duration;
    return put_token(song, pat_idx, step, &nt, (size_t)duration);
}

edit_status_t edit_pattern_set_effect(bax_song_t *song, size_t pat_idx, size_t step, const char *name) {
    loc_t l;
    edit_status_t st = head_at(song, pat_idx, step, &l);
    if (st != EDIT_OK) return st;
    bax_pattern_t *pat = &song->patterns[pat_idx];
    if (pat->tokens[l.tok].kind != BAX_TOKEN_NOTE) return EDIT_NOT_NOTE;
    if (name && name[0] != '\0') {
        if (strlen(name) >= BAX_MAX_NAME_LEN) return EDIT_RANGE;
        if (!bax_song_find_effect(song, name)) return EDIT_NOT_FOUND;
        copy_str(pat->tokens[l.tok].effect_name, sizeof(pat->tokens[l.tok].effect_name), name);
    } else {
        pat->tokens[l.tok].effect_name[0] = '\0';
    }
    pat_touch(pat);
    return EDIT_OK;
}

/* The `inst X` switch that applies to the head token at `head`: a zero-advance
 * INLINE_INST token in the run of switches immediately before it. Returns its
 * index, or pat->token_count when the head has no explicit switch. */
static size_t inst_switch_before(const bax_pattern_t *pat, size_t head) {
    size_t j = head;
    while (j > 0 && steps_token_advance(&pat->tokens[j - 1]) == 0) {
        if (pat->tokens[j - 1].kind == BAX_TOKEN_INLINE_INST) return j - 1;
        j--;
    }
    return pat->token_count;
}

/* Write an `inst <name>` switch token (zero advance: it applies to the step). */
static void make_inst_switch(bax_pat_token_t *t, const char *name) {
    memset(t, 0, sizeof(*t));
    t->kind = BAX_TOKEN_INLINE_INST;
    t->semitone = -1;
    t->octave = -1;
    copy_str(t->text, sizeof(t->text), "inst ");
    copy_str(t->text + 5, sizeof(t->text) - 5, name);
}

/* Set (or clear, with an empty name) the note's own instrument switch. The
 * switch is written as `inst <name>` before the head token, which is exactly
 * what the parser produces for a hand-written song. */
edit_status_t edit_pattern_set_inst(bax_song_t *song, size_t pat_idx, size_t step, const char *name) {
    edit_status_t st;
    bax_pattern_t *pat = pat_ready(song, pat_idx, &st);
    if (!pat) return st;
    loc_t l;
    locate(pat, step, &l);
    if (!l.found) return EDIT_RANGE;
    if (l.inside) return EDIT_INSIDE_NOTE;
    size_t at = inst_switch_before(pat, l.tok);
    int clear = !name || name[0] == '\0';
    if (!clear) {
        if (strlen(name) >= BAX_MAX_NAME_LEN) return EDIT_RANGE;
        if (!bax_song_find_instrument(song, name)) return EDIT_NOT_FOUND;
    }
    if (clear) {
        if (at < pat->token_count) {
            tok_remove(pat, at);
            pat_touch(pat);
        }
        return EDIT_OK;
    }
    if (at < pat->token_count) {
        make_inst_switch(&pat->tokens[at], name);
    } else {
        if (!tok_reserve(pat, 1)) return EDIT_NOMEM;
        tok_insert_gap(pat, l.tok, 1);
        make_inst_switch(&pat->tokens[l.tok], name);
    }
    pat_touch(pat);
    return EDIT_OK;
}

/* The instrument switch in force at `step` ("" for the channel default). */
const char *edit_pattern_inst_at(const bax_pattern_t *pat, size_t step) {
    if (!pat) return "";
    loc_t l;
    locate(pat, step, &l);
    if (!l.found) return "";
    size_t at = inst_switch_before(pat, l.tok);
    if (at >= pat->token_count) return "";
    const char *text = pat->tokens[at].text;
    return strncmp(text, "inst ", 5) == 0 ? text + 5 : text;
}

/* A pattern name the language accepts: identifier characters, not starting with
 * a digit (that would read as a number) and not a note name ("e1"). */
static bool pattern_name_ok(const char *name) {
    char probe[BAX_MAX_NAME_LEN];
    size_t n;
    if (!name || !name[0] || strlen(name) >= BAX_MAX_NAME_LEN) return false;
    if (name[0] >= '0' && name[0] <= '9') return false;
    if (!is_ident(name)) return false;
    /* The tokenizer folds note letters to upper case, so probe it that way. */
    n = strlen(name);
    memcpy(probe, name, n + 1);
    if (probe[0] >= 'a' && probe[0] <= 'z') probe[0] = (char)(probe[0] - 'a' + 'A');
    if (steps_parse_note(probe, NULL)) return false;
    return true;
}

/* Does the channel reference `r` name `old_name` (bare, or with `:mods` /
 * `*n`)? */
static bool ref_names(const char *r, const char *old_name) {
    size_t n = strlen(old_name);
    if (strncmp(r, old_name, n) != 0) return false;
    return r[n] == '\0' || r[n] == ':' || r[n] == '*';
}

/* A heap copy of reference `r` with `<old>` replaced by `<new>`, keeping the
 * `:mods` / `*n` suffix. NULL only on allocation failure. */
static char *ref_rebuilt(const char *r, const char *old_name, const char *new_name) {
    size_t n = strlen(old_name);
    char buf[BAX_MAX_STR_LEN];
    copy_str(buf, sizeof(buf), new_name);
    size_t len = strlen(buf);
    copy_str(buf + len, sizeof(buf) - len, r + n);
    return bax_strdup(buf);
}

/* Rename a pattern everywhere the model refers to it by name: sequences (which
 * drop their preserved raw text so the writer regenerates the item), section
 * role parts, and `channel N => pat <refs>`. */
edit_status_t edit_pattern_rename(bax_song_t *song, size_t pat_idx, const char *name) {
    if (!song || pat_idx >= song->pattern_count) return EDIT_RANGE;
    if (!pattern_name_ok(name)) return EDIT_NAME_SHAPE;
    bax_pattern_t *pat = &song->patterns[pat_idx];
    if (strcmp(pat->name, name) == 0) return EDIT_OK;
    if (bax_song_find_pattern(song, name)) return EDIT_NAME_TAKEN;

    char old_name[BAX_MAX_NAME_LEN];
    copy_str(old_name, sizeof(old_name), pat->name);

    /* Build every replacement string first, so a failed allocation leaves the
     * pattern *and* every reference untouched: nothing is written until all of
     * them exist. */
    size_t need = 0;
    for (size_t i = 0; i < song->section_count; i++) {
        const bax_section_t *sec = &song->sections[i];
        for (size_t p = 0; p < sec->part_count; p++)
            for (size_t j = 0; j < sec->parts[p].pattern_count; j++)
                if (strcmp(sec->parts[p].patterns[j], old_name) == 0) need++;
    }
    for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        const bax_channel_t *chan = &song->channels[ch];
        if (!chan->ref_is_pat) continue;
        for (size_t i = 0; i < chan->ref_count; i++)
            if (ref_names(chan->ref_names[i], old_name)) need++;
    }
    char **fresh = NULL;
    size_t made = 0;
    if (need > 0) {
        int ok = 1;
        fresh = (char **)bax_malloc(need * sizeof(char *));
        if (!fresh) return EDIT_NOMEM;
        for (size_t i = 0; i < song->section_count && ok; i++) {
            const bax_section_t *sec = &song->sections[i];
            for (size_t p = 0; p < sec->part_count && ok; p++) {
                for (size_t j = 0; j < sec->parts[p].pattern_count; j++) {
                    if (strcmp(sec->parts[p].patterns[j], old_name) != 0) continue;
                    char *dup = bax_strdup(name);
                    if (!dup) { ok = 0; break; }
                    fresh[made++] = dup;
                }
            }
        }
        for (int ch = 0; ch < BAX_MAX_CHANNELS && ok; ch++) {
            const bax_channel_t *chan = &song->channels[ch];
            if (!chan->ref_is_pat) continue;
            for (size_t i = 0; i < chan->ref_count; i++) {
                if (!ref_names(chan->ref_names[i], old_name)) continue;
                char *dup = ref_rebuilt(chan->ref_names[i], old_name, name);
                if (!dup) { ok = 0; break; }
                fresh[made++] = dup;
            }
        }
        if (!ok) {
            for (size_t k = 0; k < made; k++) bax_free(fresh[k]);
            bax_free(fresh);
            return EDIT_NOMEM;
        }
    }

    /* Commit: every string exists, so nothing below can fail. */
    size_t k = 0;
    for (size_t i = 0; i < song->sequence_count; i++) {
        bax_sequence_t *sq = &song->sequences[i];
        for (size_t j = 0; j < sq->item_count; j++) {
            bax_seq_item_t *it = &sq->items[j];
            if (strcmp(it->pattern_name, old_name) != 0) continue;
            copy_str(it->pattern_name, sizeof(it->pattern_name), name);
            it->raw[0] = '\0'; /* the writer regenerates the item text */
        }
    }
    for (size_t i = 0; i < song->section_count; i++) {
        bax_section_t *sec = &song->sections[i];
        for (size_t p = 0; p < sec->part_count; p++) {
            bax_section_part_t *part = &sec->parts[p];
            for (size_t j = 0; j < part->pattern_count; j++) {
                if (strcmp(part->patterns[j], old_name) != 0) continue;
                bax_free(part->patterns[j]);
                part->patterns[j] = fresh[k++];
            }
        }
    }
    for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        bax_channel_t *chan = &song->channels[ch];
        if (!chan->ref_is_pat) continue;
        for (size_t i = 0; i < chan->ref_count; i++) {
            if (!ref_names(chan->ref_names[i], old_name)) continue;
            bax_free(chan->ref_names[i]);
            chan->ref_names[i] = fresh[k++];
        }
    }
    if (fresh) bax_free(fresh);
    copy_str(pat->name, sizeof(pat->name), name);
    return EDIT_OK;
}

edit_status_t edit_pattern_nudge(bax_song_t *song, size_t pat_idx, size_t step, int semitones) {
    loc_t l;
    edit_status_t st = head_at(song, pat_idx, step, &l);
    if (st != EDIT_OK) return st;
    const bax_pat_token_t *t = &song->patterns[pat_idx].tokens[l.tok];
    if (t->kind != BAX_TOKEN_NOTE) return EDIT_NOT_NOTE;
    int midi = clampi(steps_midi_from(t->semitone, t->octave) + semitones, STEPS_MIDI_MIN, STEPS_MIDI_MAX);
    return edit_pattern_set_note(song, pat_idx, step, midi);
}

/* ------------------------------------------------------------------------ */
/* Sequences / chain                                                         */
/* ------------------------------------------------------------------------ */

static void seq_item_make(bax_seq_item_t *it, const char *pattern_name) {
    memset(it, 0, sizeof(*it));
    it->vol_override = -1;
    copy_str(it->pattern_name, sizeof(it->pattern_name), pattern_name);
    copy_str(it->raw, sizeof(it->raw), pattern_name);
}

edit_status_t edit_seq_new(bax_song_t *song, size_t *idx_out) {
    char name[BAX_MAX_NAME_LEN];
    for (int n = (int)song->sequence_count + 1; n < 10000; n++) {
        bax_snprintf(name, sizeof(name), "s%d", n);
        if (!bax_song_find_sequence(song, name)) break;
    }
    if (!bax_song_add_sequence(song, name)) return EDIT_NOMEM;
    if (idx_out) *idx_out = song->sequence_count - 1;
    return EDIT_OK;
}

edit_status_t edit_seq_insert(bax_song_t *song, size_t seq_idx, size_t pos, size_t pat_idx) {
    if (seq_idx >= song->sequence_count || pat_idx >= song->pattern_count) return EDIT_NOT_FOUND;
    bax_sequence_t *seq = &song->sequences[seq_idx];
    if (pos > seq->item_count) return EDIT_RANGE;
    if (seq->item_count >= seq->item_capacity) {
        size_t cap = seq->item_capacity ? seq->item_capacity * 2 : 8;
        bax_seq_item_t *n = (bax_seq_item_t *)bax_realloc(seq->items, cap * sizeof(bax_seq_item_t));
        if (!n) return EDIT_NOMEM;
        seq->items = n;
        seq->item_capacity = cap;
    }
    for (size_t i = seq->item_count; i > pos; i--) seq->items[i] = seq->items[i - 1];
    seq_item_make(&seq->items[pos], song->patterns[pat_idx].name);
    seq->item_count++;
    return EDIT_OK;
}

edit_status_t edit_seq_remove(bax_song_t *song, size_t seq_idx, size_t pos) {
    if (seq_idx >= song->sequence_count) return EDIT_NOT_FOUND;
    bax_sequence_t *seq = &song->sequences[seq_idx];
    if (pos >= seq->item_count) return EDIT_RANGE;
    for (size_t i = pos; i + 1 < seq->item_count; i++) seq->items[i] = seq->items[i + 1];
    seq->item_count--;
    return EDIT_OK;
}

edit_status_t edit_seq_move(bax_song_t *song, size_t seq_idx, size_t from, size_t to) {
    if (seq_idx >= song->sequence_count) return EDIT_NOT_FOUND;
    bax_sequence_t *seq = &song->sequences[seq_idx];
    if (from >= seq->item_count || to >= seq->item_count) return EDIT_RANGE;
    if (from == to) return EDIT_OK;
    bax_seq_item_t tmp = seq->items[from];
    if (from < to) {
        for (size_t i = from; i < to; i++) seq->items[i] = seq->items[i + 1];
    } else {
        for (size_t i = from; i > to; i--) seq->items[i] = seq->items[i - 1];
    }
    seq->items[to] = tmp;
    return EDIT_OK;
}

static bool raw_has_repeat(const char *raw) {
    return strchr(raw, '*') != NULL;
}

edit_status_t edit_seq_set_pattern(bax_song_t *song, size_t seq_idx, size_t pos, size_t pat_idx) {
    if (seq_idx >= song->sequence_count || pat_idx >= song->pattern_count) return EDIT_NOT_FOUND;
    bax_sequence_t *seq = &song->sequences[seq_idx];
    if (pos >= seq->item_count) return EDIT_RANGE;
    bax_seq_item_t *it = &seq->items[pos];
    const char *name = song->patterns[pat_idx].name;
    const char *raw = it->raw[0] != '\0' ? it->raw : it->pattern_name;
    /* Keep everything after the pattern name (modifiers) verbatim. */
    const char *suffix = raw;
    while (*suffix && *suffix != ':' && *suffix != '*') suffix++;
    char out[BAX_MAX_STR_LEN];
    if (strlen(name) + strlen(suffix) >= sizeof(out)) return EDIT_RANGE;
    bax_snprintf(out, sizeof(out), "%s%s", name, suffix);
    copy_str(it->raw, sizeof(it->raw), out);
    copy_str(it->pattern_name, sizeof(it->pattern_name), name);
    return EDIT_OK;
}

edit_status_t edit_seq_set_oct(bax_song_t *song, size_t seq_idx, size_t pos, int oct) {
    if (seq_idx >= song->sequence_count) return EDIT_NOT_FOUND;
    bax_sequence_t *seq = &song->sequences[seq_idx];
    if (pos >= seq->item_count) return EDIT_RANGE;
    if (oct < EDIT_OCT_OFFSET_MIN || oct > EDIT_OCT_OFFSET_MAX) return EDIT_RANGE;
    bax_seq_item_t *it = &seq->items[pos];
    if (it->raw[0] == '\0') copy_str(it->raw, sizeof(it->raw), it->pattern_name);
    if (raw_has_repeat(it->raw)) return EDIT_SEQ_REPEAT;

    char out[BAX_MAX_STR_LEN];
    const char *at = strstr(it->raw, ":oct(");
    size_t keep_head = at ? (size_t)(at - it->raw) : strlen(it->raw);
    const char *tail = "";
    if (at) {
        tail = at + 5;
        while (*tail && *tail != ')') tail++;
        if (*tail == ')') tail++;
    }
    size_t o = 0;
    for (size_t i = 0; i < keep_head && o + 1 < sizeof(out); i++) out[o++] = it->raw[i];
    for (const char *p = tail; *p && o + 1 < sizeof(out); p++) out[o++] = *p;
    out[o] = '\0';
    if (oct != 0) {
        char add[16];
        bax_snprintf(add, sizeof(add), ":oct(%d)", oct);
        if (strlen(out) + strlen(add) >= sizeof(out)) return EDIT_RANGE;
        size_t n = strlen(out);
        copy_str(out + n, sizeof(out) - n, add);
    }
    copy_str(it->raw, sizeof(it->raw), out);
    it->oct_offset = oct;
    return EDIT_OK;
}

edit_status_t edit_channel_chain(const bax_song_t *song, int ch, size_t *seq_idx) {
    if (!valid_channel(ch)) return EDIT_RANGE;
    const bax_channel_t *c = &song->channels[ch];
    if (c->role[0] != '\0') return EDIT_CHANNEL_ROLE;
    if (c->ref_count == 0) return EDIT_NO_SEQUENCE;
    if (c->ref_is_pat) return EDIT_CHANNEL_PAT;
    if (c->ref_count > 1) return EDIT_CHANNEL_MULTI;
    const bax_sequence_t *s = bax_song_find_sequence(song, c->ref_names[0]);
    if (!s) return EDIT_CHANNEL_MODS;
    if (seq_idx) *seq_idx = (size_t)(s - song->sequences);
    return EDIT_OK;
}

edit_status_t edit_channel_bind_seq(bax_song_t *song, int ch, size_t seq_idx) {
    if (!valid_channel(ch)) return EDIT_RANGE;
    if (seq_idx >= song->sequence_count) return EDIT_NOT_FOUND;
    bax_channel_t *c = &song->channels[ch];
    if (c->role[0] != '\0') return EDIT_CHANNEL_ROLE;
    if (c->ref_capacity < 1 || !c->ref_names) {
        char **n = (char **)bax_realloc(c->ref_names, sizeof(char *));
        if (!n) return EDIT_NOMEM;
        c->ref_names = n;
        c->ref_capacity = 1;
    }
    char *dup = bax_strdup(song->sequences[seq_idx].name);
    if (!dup) return EDIT_NOMEM;
    for (size_t i = 0; i < c->ref_count; i++) bax_free(c->ref_names[i]);
    c->ref_names[0] = dup;
    c->ref_count = 1;
    c->ref_is_pat = false;
    return EDIT_OK;
}

edit_status_t edit_channel_set_inst(bax_song_t *song, int ch, size_t inst_idx) {
    if (!valid_channel(ch)) return EDIT_RANGE;
    if (inst_idx >= song->instrument_count) return EDIT_NOT_FOUND;
    copy_str(song->channels[ch].default_inst, sizeof(song->channels[ch].default_inst),
             song->instruments[inst_idx].name);
    return EDIT_OK;
}

int edit_channel_inst_index(const bax_song_t *song, int ch) {
    if (!valid_channel(ch) || song->channels[ch].default_inst[0] == '\0') return -1;
    const bax_instrument_t *in = bax_song_find_instrument(song, song->channels[ch].default_inst);
    return in ? (int)(in - song->instruments) : -1;
}

int edit_channel_first_pattern(const bax_song_t *song, int ch) {
    if (!valid_channel(ch)) return -1;
    const bax_channel_t *c = &song->channels[ch];
    if (c->ref_count == 0) return -1;
    if (c->ref_is_pat) {
        char name[BAX_MAX_NAME_LEN];
        size_t i = 0;
        while (c->ref_names[0][i] && c->ref_names[0][i] != ':' && c->ref_names[0][i] != '*' &&
               i + 1 < sizeof(name)) {
            name[i] = c->ref_names[0][i];
            i++;
        }
        name[i] = '\0';
        const bax_pattern_t *p = bax_song_find_pattern(song, name);
        return p ? (int)(p - song->patterns) : -1;
    }
    size_t sidx;
    if (edit_channel_chain(song, ch, &sidx) != EDIT_OK) return -1;
    const bax_sequence_t *s = &song->sequences[sidx];
    if (s->item_count == 0) return -1;
    const bax_pattern_t *p = bax_song_find_pattern(song, s->items[0].pattern_name);
    return p ? (int)(p - song->patterns) : -1;
}

/* ------------------------------------------------------------------------ */
/* Song structure (feature 012): sections + forms                            */
/* ------------------------------------------------------------------------ */

const char *const edit_role_names[EDIT_ROLE_COUNT] = {
    "mel", "harm", "bass", "perc"
};

static bool song_is_classic(const bax_song_t *song) {
    if (song->section_count > 0 || song->form_count > 0) return false;
    if (song->channel_auto_form) return false;
    for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        if (song->channels[ch].role[0] != '\0') return false;
    }
    return true;
}

edit_status_t edit_song_editable(const bax_song_t *song) {
    if (song_is_classic(song)) return EDIT_OK;
    if (song->form_count == 0) return EDIT_NO_FORM;
    if (song->section_count == 0) return EDIT_NO_SECTION;
    for (size_t s = 0; s < song->section_count; s++) {
        const bax_section_t *sec = &song->sections[s];
        for (size_t p = 0; p < sec->part_count; p++) {
            if (strcmp(sec->parts[p].part_name, edit_role_names[p]) != 0)
                return EDIT_SECTION_SHAPE;
        }
    }
    if (!song->channel_auto_form) {
        for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
            if (song->channels[ch].role[0] != '\0')
                return EDIT_SECTION_SHAPE;
        }
    }
    return EDIT_OK;
}

edit_status_t edit_song_make_sectional(bax_song_t *song) {
    if (!song_is_classic(song)) return EDIT_SECTION_SHAPE;
    size_t sec_idx;
    edit_status_t st = edit_section_new(song, &sec_idx);
    if (st != EDIT_OK) return st;
    bax_section_t *sec = &song->sections[sec_idx];
    for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        size_t seq_idx;
        if (edit_channel_chain(song, ch, &seq_idx) != EDIT_OK) continue;
        const bax_sequence_t *sq = &song->sequences[seq_idx];
        bax_section_part_t *part = &sec->parts[ch];
        copy_str(part->part_name, sizeof(part->part_name), edit_role_names[ch]);
        for (size_t i = 0; i < sq->item_count; i++) {
            const char *pn = sq->items[i].pattern_name;
            if (!pn[0]) continue;
            if (part->pattern_count >= part->pattern_capacity) {
                size_t cap = part->pattern_capacity ? part->pattern_capacity * 2 : 8;
                char **n = (char **)bax_realloc(part->patterns, cap * sizeof(char *));
                if (!n) return EDIT_NOMEM;
                part->patterns = n;
                part->pattern_capacity = cap;
            }
            size_t pnlen = strlen(pn);
            char *copy = (char *)bax_malloc(pnlen + 1);
            if (!copy) return EDIT_NOMEM;
            memcpy(copy, pn, pnlen + 1);
            part->patterns[part->pattern_count++] = copy;
        }
        sec->part_count = (size_t)(ch + 1 > (int)sec->part_count ? ch + 1 : (int)sec->part_count);
    }
    size_t form_idx;
    st = edit_form_new(song, &form_idx);
    if (st != EDIT_OK) return st;
    st = edit_form_insert(song, form_idx, 0, sec_idx);
    if (st != EDIT_OK) return st;
    st = edit_auto_form_set(song, form_idx);
    return st;
}

static int role_part_index(const bax_section_t *sec, int role) {
    for (size_t i = 0; i < sec->part_count; i++) {
        if (strcmp(sec->parts[i].part_name, edit_role_names[role]) == 0)
            return (int)i;
    }
    return -1;
}

static bax_section_part_t *role_part(bax_section_t *sec, int role) {
    int i = role_part_index(sec, role);
    if (i >= 0) return &sec->parts[i];
    if (sec->part_count >= BAX_MAX_CHANNELS) return NULL;
    size_t p = sec->part_count;
    memset(&sec->parts[p], 0, sizeof(sec->parts[p]));
    copy_str(sec->parts[p].part_name, sizeof(sec->parts[p].part_name), edit_role_names[role]);
    sec->part_count++;
    return &sec->parts[p];
}

edit_status_t edit_section_new(bax_song_t *song, size_t *idx_out) {
    char name[BAX_MAX_NAME_LEN];
    for (int n = (int)song->section_count + 1; n < 10000; n++) {
        bax_snprintf(name, sizeof(name), "section%d", n);
        if (!bax_song_find_section(song, name)) break;
    }
    bax_section_t *sec = bax_song_add_section(song, name);
    if (!sec) return EDIT_NOMEM;
    for (int r = 0; r < BAX_MAX_CHANNELS; r++) {
        memset(&sec->parts[r], 0, sizeof(sec->parts[r]));
        copy_str(sec->parts[r].part_name, sizeof(sec->parts[r].part_name), edit_role_names[r]);
    }
    sec->part_count = BAX_MAX_CHANNELS;
    if (idx_out) *idx_out = song->section_count - 1;
    return EDIT_OK;
}

edit_status_t edit_section_rename(bax_song_t *song, size_t sec, const char *name) {
    bax_section_t *s;
    size_t need = 0, made = 0;
    char **fresh = NULL;
    if (!song || sec >= song->section_count) return EDIT_RANGE;
    if (!pattern_name_ok(name)) return EDIT_NAME_SHAPE;
    s = &song->sections[sec];
    if (strcmp(s->name, name) == 0) return EDIT_OK;
    for (size_t i = 0; i < song->section_count; i++) {
        if (i != sec && strcmp(song->sections[i].name, name) == 0) return EDIT_NAME_TAKEN;
    }

    /* Forms reference sections by name, so every reference is replaced with a
     * fresh copy: build them all first, then swap, so a failed allocation leaves
     * the section and every form untouched. */
    for (size_t f = 0; f < song->form_count; f++) {
        for (size_t i = 0; i < song->forms[f].section_count; i++) {
            if (strcmp(song->forms[f].section_names[i], s->name) == 0) need++;
        }
    }
    if (need) {
        fresh = (char **)bax_malloc(need * sizeof(char *));
        if (!fresh) return EDIT_NOMEM;
        for (size_t f = 0; f < song->form_count; f++) {
            for (size_t i = 0; i < song->forms[f].section_count; i++) {
                char *dup;
                if (strcmp(song->forms[f].section_names[i], s->name) != 0) continue;
                dup = bax_strdup(name);
                if (!dup) {
                    while (made) bax_free(fresh[--made]);
                    bax_free(fresh);
                    return EDIT_NOMEM;
                }
                fresh[made++] = dup;
            }
        }
    }
    made = 0;
    for (size_t f = 0; f < song->form_count; f++) {
        for (size_t i = 0; i < song->forms[f].section_count; i++) {
            if (strcmp(song->forms[f].section_names[i], s->name) != 0) continue;
            bax_free(song->forms[f].section_names[i]);
            song->forms[f].section_names[i] = fresh[made++];
        }
    }
    if (fresh) bax_free(fresh);
    copy_str(s->name, sizeof(s->name), name);
    return EDIT_OK;
}

edit_status_t edit_section_remove(bax_song_t *song, size_t sec) {
    if (sec >= song->section_count) return EDIT_NOT_FOUND;
    /* Forms list sections by name, so removing a section a form still plays
       would leave an unresolved reference that breaks compilation. Refuse
       instead, leaving the song untouched. */
    for (size_t f = 0; f < song->form_count; f++) {
        for (size_t i = 0; i < song->forms[f].section_count; i++) {
            if (strcmp(song->forms[f].section_names[i], song->sections[sec].name) == 0)
                return EDIT_SECTION_USED;
        }
    }
    for (size_t p = 0; p < song->sections[sec].part_count; p++) {
        bax_section_part_t *part = &song->sections[sec].parts[p];
        for (size_t i = 0; i < part->pattern_count; i++) bax_free(part->patterns[i]);
        bax_free(part->patterns);
    }
    for (size_t i = sec; i + 1 < song->section_count; i++)
        song->sections[i] = song->sections[i + 1];
    song->section_count--;
    return EDIT_OK;
}

static edit_status_t part_insert(bax_section_t *sec, int role, size_t pos,
                                  size_t pat, const bax_song_t *song) {
    if (role < 0 || role >= EDIT_ROLE_COUNT) return EDIT_RANGE;
    if (pat >= song->pattern_count) return EDIT_NOT_FOUND;
    bax_section_part_t *part = role_part(sec, role);
    if (!part) return EDIT_NOMEM;
    if (pos > part->pattern_count) return EDIT_RANGE;
    if (part->pattern_count >= part->pattern_capacity) {
        size_t cap = part->pattern_capacity ? part->pattern_capacity * 2 : 8;
        char **n = (char **)bax_realloc(part->patterns, cap * sizeof(char *));
        if (!n) return EDIT_NOMEM;
        part->patterns = n;
        part->pattern_capacity = cap;
    }
    /* Allocate the copied name before shifting the entries, so a failed
       allocation leaves the part exactly as it was (no duplicated pointer
       inside the counted range, nothing pushed past it). */
    const char *pn = song->patterns[pat].name;
    size_t pnlen = strlen(pn);
    char *copy = (char *)bax_malloc(pnlen + 1);
    if (!copy) return EDIT_NOMEM;
    memcpy(copy, pn, pnlen + 1);
    for (size_t i = part->pattern_count; i > pos; i--)
        part->patterns[i] = part->patterns[i - 1];
    part->patterns[pos] = copy;
    part->pattern_count++;
    return EDIT_OK;
}

edit_status_t edit_section_insert_pattern(bax_song_t *song, size_t sec, int role, size_t pos, size_t pat) {
    if (sec >= song->section_count) return EDIT_NOT_FOUND;
    return part_insert(&song->sections[sec], role, pos, pat, song);
}

edit_status_t edit_section_remove_pattern(bax_song_t *song, size_t sec, int role, size_t pos) {
    if (sec >= song->section_count) return EDIT_NOT_FOUND;
    bax_section_t *secp = &song->sections[sec];
    int ri = role_part_index(secp, role);
    if (ri < 0) return EDIT_NOT_FOUND;
    bax_section_part_t *part = &secp->parts[ri];
    if (pos >= part->pattern_count) return EDIT_RANGE;
    bax_free(part->patterns[pos]);
    for (size_t i = pos; i + 1 < part->pattern_count; i++)
        part->patterns[i] = part->patterns[i + 1];
    part->pattern_count--;
    return EDIT_OK;
}

edit_status_t edit_section_set_pattern(bax_song_t *song, size_t sec, int role, size_t pos, size_t pat) {
    if (sec >= song->section_count) return EDIT_NOT_FOUND;
    if (pat >= song->pattern_count) return EDIT_NOT_FOUND;
    bax_section_t *secp = &song->sections[sec];
    int ri = role_part_index(secp, role);
    if (ri < 0) return EDIT_NOT_FOUND;
    bax_section_part_t *part = &secp->parts[ri];
    if (pos >= part->pattern_count) return EDIT_RANGE;
    const char *pn = song->patterns[pat].name;
    size_t pnlen = strlen(pn);
    char *copy = (char *)bax_malloc(pnlen + 1);
    if (!copy) return EDIT_NOMEM;
    memcpy(copy, pn, pnlen + 1);
    bax_free(part->patterns[pos]);
    part->patterns[pos] = copy;
    return EDIT_OK;
}

edit_status_t edit_form_new(bax_song_t *song, size_t *idx_out) {
    char name[BAX_MAX_NAME_LEN];
    for (int n = (int)song->form_count + 1; n < 10000; n++) {
        bax_snprintf(name, sizeof(name), "f%d", n);
        if (!bax_song_find_form(song, name)) break;
    }
    if (!bax_song_add_form(song, name)) return EDIT_NOMEM;
    if (idx_out) *idx_out = song->form_count - 1;
    return EDIT_OK;
}

edit_status_t edit_form_insert(bax_song_t *song, size_t form, size_t pos, size_t sec) {
    if (form >= song->form_count) return EDIT_NOT_FOUND;
    if (sec >= song->section_count) return EDIT_NOT_FOUND;
    bax_form_t *f = &song->forms[form];
    if (pos > f->section_count) return EDIT_RANGE;
    if (f->section_count >= f->section_capacity) {
        size_t cap = f->section_capacity ? f->section_capacity * 2 : 8;
        char **n = (char **)bax_realloc(f->section_names, cap * sizeof(char *));
        if (!n) return EDIT_NOMEM;
        f->section_names = n;
        f->section_capacity = cap;
    }
    /* Allocate the copied name before shifting the entries: a failed
       allocation then leaves the form untouched instead of duplicating a
       pointer inside the counted range. */
    const char *sn = song->sections[sec].name;
    size_t snlen = strlen(sn);
    char *copy = (char *)bax_malloc(snlen + 1);
    if (!copy) return EDIT_NOMEM;
    memcpy(copy, sn, snlen + 1);
    for (size_t i = f->section_count; i > pos; i--)
        f->section_names[i] = f->section_names[i - 1];
    f->section_names[pos] = copy;
    f->section_count++;
    return EDIT_OK;
}

edit_status_t edit_form_remove_at(bax_song_t *song, size_t form, size_t pos) {
    if (form >= song->form_count) return EDIT_NOT_FOUND;
    bax_form_t *f = &song->forms[form];
    if (pos >= f->section_count) return EDIT_RANGE;
    bax_free(f->section_names[pos]);
    for (size_t i = pos; i + 1 < f->section_count; i++)
        f->section_names[i] = f->section_names[i + 1];
    f->section_count--;
    return EDIT_OK;
}

edit_status_t edit_form_move(bax_song_t *song, size_t form, size_t from, size_t to) {
    if (form >= song->form_count) return EDIT_NOT_FOUND;
    bax_form_t *f = &song->forms[form];
    if (from >= f->section_count || to >= f->section_count) return EDIT_RANGE;
    if (from == to) return EDIT_OK;
    char *tmp = f->section_names[from];
    if (from < to) {
        for (size_t i = from; i < to; i++)
            f->section_names[i] = f->section_names[i + 1];
    } else {
        for (size_t i = from; i > to; i--)
            f->section_names[i] = f->section_names[i - 1];
    }
    f->section_names[to] = tmp;
    return EDIT_OK;
}

edit_status_t edit_auto_form_set(bax_song_t *song, size_t form_idx) {
    if (form_idx >= song->form_count) return EDIT_NOT_FOUND;
    /* The instrument list is derived from the classic channels only during the
     * initial conversion to a sectional song. Switching to another form later
     * must keep the assignments the user has made since then (the channel
     * defaults are empty by now, so rebuilding would replace them with "lead"
     * and lose every assignment). */
    int conversion = !song->channel_auto_form;
    song->channel_auto_form = true;
    copy_str(song->auto_form_name, sizeof(song->auto_form_name), song->forms[form_idx].name);
    if (!conversion) return EDIT_OK;
    char buf[BAX_MAX_STR_LEN];
    size_t o = 0;
    for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        if (ch > 0 && o + 1 < sizeof(buf)) buf[o++] = '|';
        const char *in = song->channels[ch].default_inst[0]
                         ? song->channels[ch].default_inst
                         : "lead";
        size_t inlen = strlen(in);
        if (o + inlen >= sizeof(buf)) return EDIT_RANGE;
        memcpy(buf + o, in, inlen);
        o += inlen;
    }
    buf[o] = '\0';
    copy_str(song->auto_form_inst, sizeof(song->auto_form_inst), buf);
    /* Clear per-channel inst/refs since channel auto form replaces them. The
       reference strings are owned copies, so free them rather than just
       dropping the count (otherwise the conversion leaks them). */
    for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        bax_channel_t *c = &song->channels[ch];
        c->default_inst[0] = '\0';
        for (size_t i = 0; i < c->ref_count; i++) bax_free(c->ref_names[i]);
        c->ref_count = 0;
        c->ref_is_pat = false;
    }
    return EDIT_OK;
}

/* Replace entry `ch` of the structured song's per-channel instrument list
 * (`channel auto form <f> inst=a|b|c|d`). */
edit_status_t edit_auto_form_set_inst(bax_song_t *song, int ch, const char *name) {
    char buf[BAX_MAX_STR_LEN];
    const char *parts[BAX_MAX_CHANNELS];
    size_t len[BAX_MAX_CHANNELS];
    int count = 0;
    size_t o = 0;
    if (!song->channel_auto_form) return EDIT_NOT_SECTIONAL;
    if (ch < 0 || ch >= BAX_MAX_CHANNELS) return EDIT_RANGE;
    if (!name || !name[0] || strlen(name) >= BAX_MAX_NAME_LEN) return EDIT_RANGE;
    if (!bax_song_find_instrument(song, name)) return EDIT_NOT_FOUND;

    /* Split the current list (missing entries stay missing). */
    {
        const char *p = song->auto_form_inst;
        while (*p && count < BAX_MAX_CHANNELS) {
            const char *end = p;
            while (*end && *end != '|') end++;
            parts[count] = p;
            len[count] = (size_t)(end - p);
            count++;
            p = (*end == '|') ? end + 1 : end;
        }
    }
    for (int i = 0; i < BAX_MAX_CHANNELS; i++) {
        const char *src = (i == ch) ? name : ((i < count) ? parts[i] : "");
        size_t n = (i == ch) ? strlen(name) : ((i < count) ? len[i] : 0);
        if (i > 0) {
            if (o + 1 >= sizeof(buf)) return EDIT_RANGE;
            buf[o++] = '|';
        }
        if (o + n >= sizeof(buf)) return EDIT_RANGE;
        memcpy(buf + o, src, n);
        o += n;
    }
    buf[o] = '\0';
    copy_str(song->auto_form_inst, sizeof(song->auto_form_inst), buf);
    return EDIT_OK;
}

/* Index of the instrument entry for channel `ch` in the auto-form list, or -1. */
int edit_auto_form_inst_index(const bax_song_t *song, int ch) {
    const char *p;
    int i = 0;
    if (!song->channel_auto_form || ch < 0 || ch >= BAX_MAX_CHANNELS) return -1;
    p = song->auto_form_inst;
    for (i = 0; i < BAX_MAX_CHANNELS; i++) {
        const char *end = p;
        char name[BAX_MAX_NAME_LEN];
        size_t n;
        while (*end && *end != '|') end++;
        n = (size_t)(end - p);
        if (n >= sizeof(name)) n = sizeof(name) - 1;
        memcpy(name, p, n);
        name[n] = '\0';
        if (i == ch) {
            const bax_instrument_t *in = name[0] ? bax_song_find_instrument(song, name) : NULL;
            return in ? (int)(in - song->instruments) : -1;
        }
        if (!*end) break;
        p = end + 1;
    }
    return -1;
}

int edit_section_role_pattern_count(const bax_song_t *song, size_t sec, int role) {
    if (sec >= song->section_count || role < 0 || role >= EDIT_ROLE_COUNT) return 0;
    for (size_t i = 0; i < song->sections[sec].part_count; i++) {
        if (strcmp(song->sections[sec].parts[i].part_name, edit_role_names[role]) == 0)
            return (int)song->sections[sec].parts[i].pattern_count;
    }
    return 0;
}

void mix_reset(mix_state_t *mix) {
    mix->mute = 0;
    mix->solo = 0;
}

void mix_toggle_mute(mix_state_t *mix, int ch) {
    if (valid_channel(ch)) mix->mute ^= (uint8_t)(1u << ch);
}

void mix_toggle_solo(mix_state_t *mix, int ch) {
    /* Solo is exclusive: soloing a channel unsolos the others. */
    if (!valid_channel(ch)) return;
    uint8_t bit = (uint8_t)(1u << ch);
    mix->solo = (mix->solo & bit) ? 0 : bit;
}

uint8_t mix_audible_mask(const mix_state_t *mix) {
    /* Solo takes precedence over mute: a soloed channel sounds even if it was
     * muted (mute is otherwise honoured while solo is clear). Solo is exclusive
     * (see mix_toggle_solo), so it is at most a single channel. */
    if (mix->solo) return mix->solo & 0x0F;
    return (uint8_t)(0x0F & ~mix->mute);
}

/* ------------------------------------------------------------------------ */
/* New song                                                                  */
/* ------------------------------------------------------------------------ */

static edit_status_t add_inst(bax_song_t *song, const char *name, bax_voice_type_t type,
                              int32_t duty, int env_level) {
    bax_instrument_t *in = bax_song_add_instrument(song, name, type);
    if (!in) return EDIT_NOMEM;
    if (type == BAX_VOICE_WAVE) {
        wave_fill_preset(&in->wave, EDIT_WAVE_DEFAULT);
        return EDIT_OK;
    }
    if (duty > 0) in->duty_x1000 = duty;
    if (type == BAX_VOICE_NOISE) in->noise_width = 15;
    in->env.present = true;
    in->env.level = (uint8_t)env_level;
    in->env.direction = BAX_ENV_DIR_DOWN;
    in->env.period = 1;
    return EDIT_OK;
}

edit_status_t edit_new_song(bax_song_t *song) {
    static const struct {
        const char *name;
        bax_voice_type_t type;
        int32_t duty;
        int env;
    } k_inst[4] = {
        { "lead", BAX_VOICE_PULSE1, 50000, 12 },
        { "harmony", BAX_VOICE_PULSE2, 25000, 10 },
        { "bass", BAX_VOICE_WAVE, 0, 0 },
        { "hat", BAX_VOICE_NOISE, 0, 10 },
    };
    edit_status_t st;
    for (int i = 0; i < 4; i++) {
        st = add_inst(song, k_inst[i].name, k_inst[i].type, k_inst[i].duty, k_inst[i].env);
        if (st != EDIT_OK) return st;
    }
    for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        size_t pat, seq;
        st = edit_pattern_new(song, &pat);
        if (st != EDIT_OK) return st;
        st = edit_seq_new(song, &seq);
        if (st != EDIT_OK) return st;
        st = edit_seq_insert(song, seq, 0, pat);
        if (st != EDIT_OK) return st;
        st = edit_channel_set_inst(song, ch, (size_t)ch);
        if (st != EDIT_OK) return st;
        st = edit_channel_bind_seq(song, ch, seq);
        if (st != EDIT_OK) return st;
    }
    return EDIT_OK;
}
