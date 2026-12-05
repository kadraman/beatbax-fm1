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

#include "composer.h"
#include "steps.h"
#include "bax_libc.h"

#define CHAIN_TILES_PER_PAGE 8
#define OCTAVE_MIN (-3)
#define OCTAVE_MAX 3

/* ------------------------------------------------------------------------ */
/* Helpers                                                                   */
/* ------------------------------------------------------------------------ */

static int clampi(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void toast(composer_t *c, const char *text) {
    size_t i = 0;
    while (i + 1 < sizeof(c->toast) && text[i]) {
        c->toast[i] = text[i];
        i++;
    }
    c->toast[i] = '\0';
    c->toast_at = c->now;
    c->toast_on = 1;
    c->redraw |= CW_TOAST;
}

static void toast_status(composer_t *c, edit_status_t st) {
    toast(c, edit_status_text(st));
}

static void body(composer_t *c) {
    c->redraw |= CW_BODY | CW_KNOBS;
}

/* Apply an edit result: success marks the model changed, failure shows the reason. */
static void done(composer_t *c, edit_status_t st) {
    if (st == EDIT_OK) {
        c->events |= CEV_MODEL_CHANGED;
        body(c);
    } else {
        toast_status(c, st);
    }
}

static int step_mult(const composer_t *c) {
    return c->coarse ? 5 : 1;
}

page_t composer_page(const composer_t *c) {
    return nav_page(&c->nav);
}

int composer_voice(const composer_t *c) {
    if (c->inst < 0 || (size_t)c->inst >= c->song->instrument_count) return 0;
    return (int)c->song->instruments[c->inst].type;
}

uint8_t composer_audible_mask(const composer_t *c) {
    return mix_audible_mask(&c->mix);
}

static int pattern_total(const composer_t *c) {
    if (c->pat < 0 || (size_t)c->pat >= c->song->pattern_count) return 0;
    return (int)steps_pattern_length(&c->song->patterns[c->pat]);
}

/* Keep every selection inside the model after any edit or selection change. */
static void clamp_state(composer_t *c) {
    const bax_song_t *s = c->song;
    if (c->channel >= BAX_MAX_CHANNELS) c->channel = BAX_MAX_CHANNELS - 1;
    if (s->pattern_count == 0) c->pat = -1;
    else c->pat = (int16_t)clampi(c->pat, 0, (int)s->pattern_count - 1);
    if (s->instrument_count == 0) c->inst = -1;
    else c->inst = (int16_t)clampi(c->inst, 0, (int)s->instrument_count - 1);

    int total = pattern_total(c);
    int max_step = total < EDIT_PAT_MAX_STEPS ? total : (total > 0 ? total - 1 : 0);
    if (c->step > max_step) c->step = (uint16_t)max_step;

    size_t seq;
    if (edit_channel_chain(s, c->channel, &seq) == EDIT_OK) {
        size_t n = s->sequences[seq].item_count;
        if (c->tile >= n) c->tile = n ? (uint16_t)(n - 1) : 0;
    } else {
        c->tile = 0;
    }
    if (c->wave_cursor > 31) c->wave_cursor = 31;
    if (c->wave_scroll > 16) c->wave_scroll = 16;
    if (c->vib_eff >= (int)s->effect_count) c->vib_eff = -1;
    if (c->arp_eff >= (int)s->effect_count) c->arp_eff = -1;
}

/* Channel changed: follow it with the pattern and instrument selections. */
static void select_channel(composer_t *c, int ch) {
    ch = clampi(ch, 0, BAX_MAX_CHANNELS - 1);
    if (ch == c->channel) return;
    c->channel = (uint8_t)ch;
    int p = edit_channel_first_pattern(c->song, ch);
    if (p >= 0) c->pat = (int16_t)p;
    int i = edit_channel_inst_index(c->song, ch);
    if (i >= 0) c->inst = (int16_t)i;
    c->step = 0;
    c->tile = 0;
    clamp_state(c);
    body(c);
}

static int first_named_effect_of(const bax_song_t *s, bax_effect_type_t type) {
    return edit_effect_nth(s, type, 0);
}

/* Effect picker list: entry 0 is "none", then every named effect in order. */
static size_t fx_list_count(const bax_song_t *s) {
    size_t n = 1;
    for (size_t i = 0; i < s->effect_count; i++) {
        if (!s->effects[i].is_inline) n++;
    }
    return n;
}

static const char *fx_list_name(const bax_song_t *s, size_t n) {
    if (n == 0) return "";
    size_t k = 0;
    for (size_t i = 0; i < s->effect_count; i++) {
        if (s->effects[i].is_inline) continue;
        k++;
        if (k == n) return s->effects[i].name;
    }
    return "";
}

static size_t fx_list_index(const bax_song_t *s, const char *name) {
    if (!name || !name[0]) return 0;
    size_t k = 0;
    for (size_t i = 0; i < s->effect_count; i++) {
        if (s->effects[i].is_inline) continue;
        k++;
        if (strcmp(s->effects[i].name, name) == 0) return k;
    }
    return 0;
}

/* The cell under the Pattern cursor. Returns the total step count; *has is set
 * when the cursor is on a real cell (not the append position). */
static size_t cursor_cell(const composer_t *c, step_cell_t *cell, int *has) {
    *has = 0;
    if (c->pat < 0) return 0;
    const bax_pattern_t *pat = &c->song->patterns[c->pat];
    size_t total = steps_layout_range(pat, c->step, cell, 1);
    *has = c->step < total;
    return total;
}

static const bax_pat_token_t *cursor_token(const composer_t *c, const step_cell_t *cell) {
    return &c->song->patterns[c->pat].tokens[cell->tok];
}

static int instrument_index_by_name(const bax_song_t *s, const char *name) {
    const bax_instrument_t *in = bax_song_find_instrument(s, name);
    return in ? (int)(in - s->instruments) : -1;
}

static int default_note_midi(const composer_t *c) {
    return clampi(60 + 12 * c->octave, STEPS_MIDI_MIN, STEPS_MIDI_MAX);
}

/* ------------------------------------------------------------------------ */
/* Knob handlers (K1-K4)                                                     */
/* ------------------------------------------------------------------------ */

static bool need_pattern(composer_t *c) {
    if (c->pat >= 0) return true;
    toast(c, "NO PATTERN");
    return false;
}

static bool need_instrument(composer_t *c) {
    if (c->inst >= 0) return true;
    toast(c, "NO INSTRUMENT");
    return false;
}

static void pattern_note_knob(composer_t *c, int d) {
    if (!need_pattern(c)) return;
    step_cell_t cell;
    int has;
    cursor_cell(c, &cell, &has);
    if (!has) {
        done(c, edit_pattern_set_note(c->song, c->pat, c->step, default_note_midi(c)));
        return;
    }
    switch (cell.kind) {
        case STEP_NOTE:
            done(c, edit_pattern_nudge(c->song, c->pat, c->step, d));
            break;
        case STEP_HIT: {
            int cur = instrument_index_by_name(c->song, cursor_token(c, &cell)->text);
            int n = (int)c->song->instrument_count;
            int next = clampi((cur < 0 ? 0 : cur) + d, 0, n - 1);
            done(c, edit_pattern_set_hit(c->song, c->pat, c->step, c->song->instruments[next].name));
            break;
        }
        case STEP_CONT:
            toast_status(c, EDIT_INSIDE_NOTE);
            break;
        default:
            done(c, edit_pattern_set_note(c->song, c->pat, c->step, default_note_midi(c)));
            break;
    }
}

static void pattern_length_knob(composer_t *c, int d) {
    if (!need_pattern(c)) return;
    step_cell_t cell;
    int has;
    cursor_cell(c, &cell, &has);
    if (!has || cell.kind != STEP_NOTE) {
        toast_status(c, has && cell.kind == STEP_CONT ? EDIT_INSIDE_NOTE : EDIT_NOT_NOTE);
        return;
    }
    int dur = clampi((int)cell.span + d, 1, EDIT_NOTE_MAX_DURATION);
    done(c, edit_pattern_set_duration(c->song, c->pat, c->step, dur));
}

static void pattern_effect_knob(composer_t *c, int d) {
    if (!need_pattern(c)) return;
    step_cell_t cell;
    int has;
    cursor_cell(c, &cell, &has);
    if (!has || cell.kind != STEP_NOTE) {
        toast_status(c, has && cell.kind == STEP_CONT ? EDIT_INSIDE_NOTE : EDIT_NOT_NOTE);
        return;
    }
    const bax_song_t *s = c->song;
    int cur = (int)fx_list_index(s, cursor_token(c, &cell)->effect_name);
    int next = clampi(cur + d, 0, (int)fx_list_count(s) - 1);
    done(c, edit_pattern_set_effect(c->song, c->pat, c->step, fx_list_name(s, (size_t)next)));
}

static void pattern_select_knob(composer_t *c, int d) {
    if (c->song->pattern_count == 0) {
        toast(c, "NO PATTERN");
        return;
    }
    c->pat = (int16_t)clampi((c->pat < 0 ? 0 : c->pat) + d, 0, (int)c->song->pattern_count - 1);
    c->step = 0;
    clamp_state(c);
    body(c);
}

static void instrument_select_knob(composer_t *c, int d) {
    if (c->song->instrument_count == 0) {
        toast(c, "NO INSTRUMENT");
        return;
    }
    c->inst = (int16_t)clampi((c->inst < 0 ? 0 : c->inst) + d, 0, (int)c->song->instrument_count - 1);
    clamp_state(c);
    body(c);
}

static edit_inst_param_t primary_param(int voice) {
    if (voice == BAX_VOICE_WAVE) return IP_WAVE_VOL;
    if (voice == BAX_VOICE_NOISE) return IP_NOISE_WIDTH;
    return IP_DUTY;
}

static void inst_adjust(composer_t *c, edit_inst_param_t p, int arg, int d) {
    if (!need_instrument(c)) return;
    done(c, edit_inst_adjust(c->song, (size_t)c->inst, p, arg, d));
}

static void song_knob(composer_t *c, int k, int d) {
    switch (k) {
        case 0: done(c, edit_adjust_bpm(c->song, d * step_mult(c))); break;
        case 1: done(c, edit_adjust_steps_per_bar(c->song, d)); break;
        case 2: select_channel(c, c->channel + d); break;
        default: {
            if (c->song->instrument_count == 0) {
                toast(c, "NO INSTRUMENT");
                break;
            }
            int cur = edit_channel_inst_index(c->song, c->channel);
            int next = clampi((cur < 0 ? 0 : cur) + d, 0, (int)c->song->instrument_count - 1);
            edit_status_t st = edit_channel_set_inst(c->song, c->channel, (size_t)next);
            if (st == EDIT_OK) c->inst = (int16_t)next;
            done(c, st);
            break;
        }
    }
}

static void pattern_knob(composer_t *c, int k, int d) {
    switch (k) {
        case 0: pattern_note_knob(c, d); break;
        case 1: pattern_length_knob(c, d); break;
        case 2: pattern_select_knob(c, d); break;
        default: pattern_effect_knob(c, d); break;
    }
}

static void chain_knob(composer_t *c, int k, int d) {
    const bax_song_t *s = c->song;
    size_t seq = 0;
    edit_status_t st = edit_channel_chain(s, c->channel, &seq);
    if (k == 3) {
        select_channel(c, c->channel + d);
        return;
    }
    if (k == 2) {
        if (s->sequence_count == 0) {
            toast(c, "NO SEQUENCE");
            return;
        }
        int cur = st == EDIT_OK ? (int)seq : 0;
        int next = clampi(cur + d, 0, (int)s->sequence_count - 1);
        c->tile = 0;
        done(c, edit_channel_bind_seq(c->song, c->channel, (size_t)next));
        clamp_state(c);
        return;
    }
    if (st != EDIT_OK) {
        toast_status(c, st);
        return;
    }
    const bax_sequence_t *sq = &s->sequences[seq];
    if (sq->item_count == 0) {
        toast(c, "EMPTY: PRESS SELECT");
        return;
    }
    const bax_seq_item_t *it = &sq->items[c->tile];
    if (k == 0) {
        if (s->pattern_count == 0) {
            toast(c, "NO PATTERN");
            return;
        }
        const bax_pattern_t *p = bax_song_find_pattern(s, it->pattern_name);
        int cur = p ? (int)(p - s->patterns) : 0;
        int next = clampi(cur + d, 0, (int)s->pattern_count - 1);
        done(c, edit_seq_set_pattern(c->song, seq, c->tile, (size_t)next));
    } else {
        int oct = clampi(it->oct_offset + d, EDIT_OCT_OFFSET_MIN, EDIT_OCT_OFFSET_MAX);
        done(c, edit_seq_set_oct(c->song, seq, c->tile, oct));
    }
}

static void instrument_knob(composer_t *c, int k, int d) {
    int voice = composer_voice(c);
    switch (k) {
        case 0: inst_adjust(c, primary_param(voice), 0, d); break;
        case 1:
            /* Wave has no separate vol=: its level IS the wave volume (edited on K1). */
            if (voice == BAX_VOICE_WAVE) toast(c, "K2: UNUSED HERE (WAVE)");
            else inst_adjust(c, IP_VOL, 0, d);
            break;
        case 2: instrument_select_knob(c, d); break;
        default: inst_adjust(c, IP_LENGTH, 0, d * step_mult(c)); break;
    }
}

static void inst_list_knob(composer_t *c, int k, int d) {
    int voice = composer_voice(c);
    switch (k) {
        case 0: instrument_select_knob(c, d); break;
        case 1: inst_adjust(c, primary_param(voice), 0, d); break;
        case 2: inst_adjust(c, IP_VOL, 0, d); break;
        default: select_channel(c, c->channel + d); break;
    }
}

static void env_knob(composer_t *c, int k, int d) {
    if (k == 3) {
        /* K4 had no per-envelope meaning; instrument selection lives on the
         * instrument screen (K3) and SELECT. */
        toast(c, "K4: UNUSED HERE");
        return;
    }
    int voice = composer_voice(c);
    if (voice == BAX_VOICE_WAVE) {
        if (k == 0) {
            inst_adjust(c, IP_WAVE_SAMPLE, c->wave_cursor, d * step_mult(c));
        } else if (k == 1) {
            inst_adjust(c, IP_WAVE_VOL, 0, d);
        } else if (need_instrument(c)) {
            c->wave_preset = (uint8_t)clampi((int)c->wave_preset + d, 0, EDIT_WAVE_PRESETS - 1);
            done(c, edit_inst_wave_preset(c->song, (size_t)c->inst, c->wave_preset));
        }
        return;
    }
    static const edit_inst_param_t env_params[3] = { IP_ENV_LEVEL, IP_ENV_DIR, IP_ENV_PERIOD };
    inst_adjust(c, env_params[k], 0, d);
}

static void effect_select(composer_t *c, bax_effect_type_t type, int16_t *slot, int d) {
    const bax_song_t *s = c->song;
    size_t n = edit_effect_count(s, type);
    if (n == 0) {
        toast(c, "NONE YET: PRESS SELECT");
        return;
    }
    size_t cur = 0;
    for (size_t i = 0; i < n; i++) {
        if (edit_effect_nth(s, type, i) == *slot) cur = i;
    }
    int next = clampi((int)cur + d, 0, (int)n - 1);
    *slot = (int16_t)edit_effect_nth(s, type, (size_t)next);
    body(c);
}

static void lfo_knob(composer_t *c, int k, int d) {
    if (k == 3) {
        effect_select(c, BAX_EFFECT_VIBRATO, &c->vib_eff, d);
        return;
    }
    if (c->vib_eff < 0) {
        toast(c, "NO VIBRATO: PRESS SELECT");
        return;
    }
    done(c, edit_vib_adjust(c->song, (size_t)c->vib_eff, k, d));
}

static void arp_knob(composer_t *c, int k, int d) {
    if (k == 3) {
        effect_select(c, BAX_EFFECT_ARPEGGIO, &c->arp_eff, d);
        return;
    }
    if (c->arp_eff < 0) {
        toast(c, "NO ARPEGGIO: PRESS SELECT");
        return;
    }
    done(c, edit_arp_adjust(c->song, (size_t)c->arp_eff, k, d));
}

static void move_step(composer_t *c, int delta) {
    int total = pattern_total(c);
    int max_step = total < EDIT_PAT_MAX_STEPS ? total : (total > 0 ? total - 1 : 0);
    c->step = (uint16_t)clampi((int)c->step + delta, 0, max_step);
    body(c);
}

static void fx_knob(composer_t *c, int k, int d) {
    switch (k) {
        case 0: {
            int n = (int)composer_fx_count(c->song);
            c->fx_pick = (uint8_t)clampi((int)c->fx_pick + d, 0, n - 1);
            body(c);
            break;
        }
        case 1: move_step(c, d); break;
        case 2: pattern_select_knob(c, d); break;
        default:
            if (need_pattern(c)) done(c, edit_pattern_nudge(c->song, c->pat, c->step, d));
            break;
    }
}

static void scale_global_knob(composer_t *c, int k, int d, bool scale_first) {
    int which = scale_first ? k : (k + 2) & 3; /* GLOBAL: tempo, spb, root, mode */
    switch (which) {
        case 0: done(c, edit_scale_adjust_root(c->song, d)); break;
        case 1: done(c, edit_scale_adjust_mode(c->song, d)); break;
        case 2: done(c, edit_adjust_bpm(c->song, d * step_mult(c))); break;
        default: done(c, edit_adjust_steps_per_bar(c->song, d)); break;
    }
}

static void mix_knob(composer_t *c, int k, int d) {
    switch (k) {
        case 0: {
            int i = edit_channel_inst_index(c->song, c->channel);
            if (i < 0) {
                toast(c, "NO INSTRUMENT");
                break;
            }
            done(c, edit_inst_adjust(c->song, (size_t)i, IP_VOL, 0, d));
            break;
        }
        case 1:
            if ((d > 0) != ((c->mix.mute >> c->channel) & 1)) mix_toggle_mute(&c->mix, c->channel);
            c->events |= CEV_MIX_CHANGED;
            body(c);
            break;
        case 2:
            if ((d > 0) != ((c->mix.solo >> c->channel) & 1)) mix_toggle_solo(&c->mix, c->channel);
            c->events |= CEV_MIX_CHANGED;
            body(c);
            break;
        default: select_channel(c, c->channel + d); break;
    }
}

static void knob(composer_t *c, int k, int d) {
    switch (composer_page(c)) {
        case PG_SONG: song_knob(c, k, d); break;
        case PG_PATTERN: pattern_knob(c, k, d); break;
        case PG_CHAIN: chain_knob(c, k, d); break;
        case PG_INSTRUMENT: instrument_knob(c, k, d); break;
        case PG_MIX: mix_knob(c, k, d); break;
        case PG_INST_LIST: inst_list_knob(c, k, d); break;
        case PG_ENV: env_knob(c, k, d); break;
        case PG_LFO: lfo_knob(c, k, d); break;
        case PG_FX: fx_knob(c, k, d); break;
        case PG_ARP: arp_knob(c, k, d); break;
        case PG_SCALE: scale_global_knob(c, k, d, true); break;
        case PG_GLOBAL: scale_global_knob(c, k, d, false); break;
        default: break;
    }
}

/* ------------------------------------------------------------------------ */
/* Cursor / page encoders                                                    */
/* ------------------------------------------------------------------------ */

static void chain_cursor(composer_t *c, int d) {
    size_t seq;
    edit_status_t st = edit_channel_chain(c->song, c->channel, &seq);
    if (st != EDIT_OK) {
        toast_status(c, st);
        return;
    }
    int n = (int)c->song->sequences[seq].item_count;
    if (n == 0) {
        toast(c, "EMPTY: PRESS SELECT");
        return;
    }
    if (c->edit_down) {
        /* EDIT + cursor moves the tile. */
        int to = clampi((int)c->tile + d, 0, n - 1);
        if (to != c->tile) {
            edit_status_t mv = edit_seq_move(c->song, seq, c->tile, (size_t)to);
            if (mv == EDIT_OK) c->tile = (uint16_t)to;
            done(c, mv);
        }
        return;
    }
    c->tile = (uint16_t)clampi((int)c->tile + d, 0, n - 1);
    body(c);
}

static void cursor_enc(composer_t *c, int d) {
    switch (composer_page(c)) {
        case PG_SONG:
        case PG_MIX:
            select_channel(c, c->channel + d);
            break;
        case PG_PATTERN:
        case PG_FX:
            move_step(c, d);
            break;
        case PG_CHAIN:
            chain_cursor(c, d);
            break;
        case PG_INSTRUMENT:
        case PG_INST_LIST:
            instrument_select_knob(c, d);
            break;
        case PG_ENV:
            if (composer_voice(c) == BAX_VOICE_WAVE) {
                c->wave_cursor = (uint8_t)clampi((int)c->wave_cursor + d, 0, 31);
                if (c->wave_cursor < c->wave_scroll) c->wave_scroll = c->wave_cursor;
                if (c->wave_cursor >= c->wave_scroll + 16) c->wave_scroll = (uint8_t)(c->wave_cursor - 15);
                body(c);
            } else {
                toast(c, "CURSOR: WAVE INSTRUMENT ONLY");
            }
            break;
        case PG_LFO:
            effect_select(c, BAX_EFFECT_VIBRATO, &c->vib_eff, d);
            break;
        case PG_ARP:
            effect_select(c, BAX_EFFECT_ARPEGGIO, &c->arp_eff, d);
            break;
        default:
            break;
    }
}

static void page_enc(composer_t *c, int d) {
    switch (composer_page(c)) {
        case PG_PATTERN:
        case PG_FX:
            move_step(c, d * STEPS_PER_PAGE);
            break;
        case PG_CHAIN: {
            size_t seq;
            if (edit_channel_chain(c->song, c->channel, &seq) != EDIT_OK) break;
            int n = (int)c->song->sequences[seq].item_count;
            if (n == 0) break;
            c->tile = (uint16_t)clampi((int)c->tile + d * CHAIN_TILES_PER_PAGE, 0, n - 1);
            body(c);
            break;
        }
        default:
            break;
    }
}

void composer_encoder(composer_t *c, ctl_encoder_t e, int delta) {
    if (delta == 0 || (unsigned)e >= (unsigned)ENC_COUNT) return;
    if (c->nav.help) return;
    page_t page = composer_page(c);
    ctl_control_t ctl = { CTL_ENCODER, (uint8_t)e };
    if (ctl_job(page, ctl).unused) {
        char buf[COMPOSER_TOAST_LEN];
        ctl_unused_text(page, ctl, buf, sizeof(buf));
        toast(c, buf);
        return;
    }
    if (e <= ENC_K4) {
        knob(c, (int)e, delta);
    } else if (e == ENC_CURSOR) {
        cursor_enc(c, delta);
    } else if (e == ENC_PAGE) {
        page_enc(c, delta);
    } else {
        c->coarse = delta > 0 ? 1 : 0;
        toast(c, c->coarse ? "STEP: COARSE (X5)" : "STEP: FINE (X1)");
        c->redraw |= CW_STATUS;
    }
    clamp_state(c);
}

/* ------------------------------------------------------------------------ */
/* Buttons                                                                   */
/* ------------------------------------------------------------------------ */

static void open_page(composer_t *c, page_t page) {
    if (page == PG_LFO && c->vib_eff < 0) c->vib_eff = (int16_t)first_named_effect_of(c->song, BAX_EFFECT_VIBRATO);
    if (page == PG_ARP && c->arp_eff < 0) c->arp_eff = (int16_t)first_named_effect_of(c->song, BAX_EFFECT_ARPEGGIO);
    if (page == PG_FX) {
        step_cell_t cell;
        int has;
        cursor_cell(c, &cell, &has);
        c->fx_pick = 0;
        if (has && cell.kind == STEP_NOTE) {
            c->fx_pick = (uint8_t)fx_list_index(c->song, cursor_token(c, &cell)->effect_name);
        }
    }
    if (page == PG_ENV && composer_voice(c) == BAX_VOICE_WAVE) { c->wave_cursor = 0; c->wave_scroll = 0; }
    nav_open(&c->nav, page);
    c->redraw |= CW_ALL;
}

/* Replace the current song with a fresh blank one (NEW SONG on the GLO page). */
static void composer_new_song(composer_t *c) {
    bax_song_free(c->song);
    bax_song_init(c->song);
    if (edit_new_song(c->song) != EDIT_OK) {
        c->redraw |= CW_ALL;
        return;
    }
    composer_init(c, c->song);
    c->events |= CEV_SONG_RESET;
}

static void select_button(composer_t *c) {
    switch (composer_page(c)) {
        case PG_SONG: {
            int p = edit_channel_first_pattern(c->song, c->channel);
            if (p >= 0) c->pat = (int16_t)p;
            c->step = 0;
            nav_goto(&c->nav, SCREEN_PATTERN);
            c->redraw |= CW_ALL;
            break;
        }
        case PG_PATTERN:
            if (need_pattern(c)) {
                done(c, c->edit_down ? edit_pattern_set_hold(c->song, c->pat, c->step)
                                     : edit_pattern_set_rest(c->song, c->pat, c->step));
            }
            break;
        case PG_CHAIN: {
            size_t seq;
            edit_status_t st = edit_channel_chain(c->song, c->channel, &seq);
            if (st != EDIT_OK) {
                toast_status(c, st);
                break;
            }
            const bax_sequence_t *sq = &c->song->sequences[seq];
            if (c->edit_down) {
                if (sq->item_count == 0) {
                    toast(c, "EMPTY: NOTHING TO REMOVE");
                    break;
                }
                done(c, edit_seq_remove(c->song, seq, c->tile));
                clamp_state(c);
                break;
            }
            if (c->song->pattern_count == 0) {
                toast(c, "NO PATTERN");
                break;
            }
            size_t pat = c->pat >= 0 ? (size_t)c->pat : 0;
            size_t pos = 0;
            if (sq->item_count > 0) {
                /* Add the NEXT pattern after the cursor (distinct, not a duplicate). */
                const bax_pattern_t *p = bax_song_find_pattern(c->song, sq->items[c->tile].pattern_name);
                size_t cur = p ? (size_t)(p - c->song->patterns) : 0;
                pat = (cur + 1) % c->song->pattern_count;
                pos = (size_t)c->tile + 1;
            }
            st = edit_seq_insert(c->song, seq, pos, pat);
            if (st == EDIT_OK) c->tile = (uint16_t)pos;
            done(c, st);
            break;
        }
        case PG_INSTRUMENT:
        case PG_INST_LIST:
            if (need_instrument(c)) {
                done(c, edit_channel_set_inst(c->song, c->channel, (size_t)c->inst));
                if (composer_page(c) == PG_INST_LIST) {
                    nav_back(&c->nav);
                    c->redraw |= CW_ALL;
                }
            }
            break;
        case PG_MIX:
            if (c->edit_down) mix_toggle_solo(&c->mix, c->channel);
            else mix_toggle_mute(&c->mix, c->channel);
            c->events |= CEV_MIX_CHANGED;
            body(c);
            break;
        case PG_ENV:
            if (composer_voice(c) != BAX_VOICE_WAVE) {
                toast(c, "NOT A WAVE INSTRUMENT");
            } else {
                c->wave_preset = (uint8_t)((c->wave_preset + 1) % EDIT_WAVE_PRESETS);
                done(c, edit_inst_wave_preset(c->song, (size_t)c->inst, c->wave_preset));
            }
            break;
        case PG_LFO: {
            size_t idx;
            edit_status_t st = edit_effect_new(c->song, BAX_EFFECT_VIBRATO, &idx);
            if (st == EDIT_OK) c->vib_eff = (int16_t)idx;
            done(c, st);
            break;
        }
        case PG_ARP: {
            size_t idx;
            edit_status_t st = edit_effect_new(c->song, BAX_EFFECT_ARPEGGIO, &idx);
            if (st == EDIT_OK) c->arp_eff = (int16_t)idx;
            done(c, st);
            break;
        }
        case PG_FX:
            if (need_pattern(c)) {
                edit_status_t st;
                size_t base = fx_list_count(c->song);
                if (c->fx_pick < base) {
                    st = edit_pattern_set_effect(c->song, c->pat, c->step, fx_list_name(c->song, c->fx_pick));
                } else {
                    /* NEW VIBRATO / ARPEGGIO / PORTAMENTO / BEND: create + apply. */
                    static const bax_effect_type_t news[4] = {
                        BAX_EFFECT_VIBRATO, BAX_EFFECT_ARPEGGIO, BAX_EFFECT_PORTAMENTO, BAX_EFFECT_BEND
                    };
                    size_t idx;
                    st = edit_effect_new(c->song, news[c->fx_pick - base], &idx);
                    if (st == EDIT_OK)
                        st = edit_pattern_set_effect(c->song, c->pat, c->step, c->song->effects[idx].name);
                }
                done(c, st);
                if (st == EDIT_OK) {
                    nav_back(&c->nav);
                    c->redraw |= CW_ALL;
                }
            }
            break;
        case PG_SCALE: {
            int r, m;
            edit_status_t st = edit_scale_get(c->song, &r, &m);
            if (st == EDIT_OK) st = edit_scale_set(c->song, r < 0 ? 0 : -1, m);
            done(c, st);
            break;
        }
        case PG_GLOBAL:
            if (c->new_song_arm && (uint32_t)(c->now - c->new_song_at) < COMPOSER_TOAST_MS * 2) {
                c->new_song_arm = 0;
                composer_new_song(c);
            } else {
                c->new_song_arm = 1;
                c->new_song_at = c->now;
                toast(c, "NEW SONG? PRESS SELECT AGAIN");
            }
            break;
        default:
            break;
    }
}

void composer_button(composer_t *c, ctl_button_t b, int pressed, uint32_t now_ms) {
    c->now = now_ms;
    if (b == BTN_HOME) {
        if (pressed) {
            nav_home_press(&c->nav, now_ms);
            return;
        }
        nav_result_t r = nav_home_release(&c->nav, now_ms);
        if (r == NAV_RESULT_AT_HOME) toast(c, "ALREADY AT SONG");
        else if (r != NAV_RESULT_NONE) c->redraw |= CW_ALL;
        return;
    }
    if (b == BTN_EDIT) {
        c->edit_down = pressed ? 1 : 0;
        c->redraw |= CW_STATUS;
        if (!pressed) return;
    } else if (!pressed) {
        return;
    }
    if (c->nav.help || (unsigned)b >= (unsigned)BTN_COUNT) return;

    page_t page = composer_page(c);
    ctl_control_t ctl = { CTL_BUTTON, (uint8_t)b };
    if (ctl_job(page, ctl).unused) {
        char buf[COMPOSER_TOAST_LEN];
        ctl_unused_text(page, ctl, buf, sizeof(buf));
        toast(c, buf);
        return;
    }
    switch (b) {
        case BTN_SEQ:
            nav_seq(&c->nav);
            c->redraw |= CW_ALL;
            break;
        case BTN_SELECT: select_button(c); break;
        case BTN_ENV: open_page(c, PG_ENV); break;
        case BTN_LFO: open_page(c, PG_LFO); break;
        case BTN_FX: open_page(c, PG_FX); break;
        case BTN_ARP: open_page(c, PG_ARP); break;
        case BTN_GLO: open_page(c, PG_GLOBAL); break;
        case BTN_OCT_DOWN:
        case BTN_OCT_UP: {
            c->octave = (int8_t)clampi(c->octave + (b == BTN_OCT_UP ? 1 : -1), OCTAVE_MIN, OCTAVE_MAX);
            char buf[COMPOSER_TOAST_LEN];
            bax_snprintf(buf, sizeof(buf), "OCTAVE SHIFT %d", (int)c->octave);
            toast(c, buf);
            c->redraw |= CW_STATUS;
            break;
        }
        case BTN_PLAY:
            c->events |= CEV_PLAY_TOGGLE;
            break;
        case BTN_REC:
            toast(c, "REC: COMING IN 007");
            break;
        case BTN_SAVE:
            toast(c, "SAVE: NEEDS STORE (006)");
            break;
        default:
            break;
    }
    clamp_state(c);
}

void composer_raw_button(composer_t *c, int raw_id, int pressed, uint32_t now_ms) {
    c->now = now_ms;
    ctl_button_t b = ctl_button_from_raw(raw_id);
    if (b == BTN_NONE) {
        if (pressed) {
            char buf[COMPOSER_TOAST_LEN];
            bax_snprintf(buf, sizeof(buf), "BUTTON %d: NOT MAPPED YET", raw_id);
            toast(c, buf);
        }
        return;
    }
    composer_button(c, b, pressed, now_ms);
}

/* ------------------------------------------------------------------------ */
/* Note keys                                                                 */
/* ------------------------------------------------------------------------ */

void composer_note_key(composer_t *c, int key_index, int pressed) {
    if (key_index < 0 || key_index >= CTL_NOTE_KEYS) return;
    if (!pressed) {
        c->events |= CEV_AUDITION_OFF;
        return;
    }
    if (c->nav.help) return;
    int midi = steps_key_midi(key_index, c->octave);
    page_t page = composer_page(c);
    bool inst_page = page == PG_INSTRUMENT || page == PG_INST_LIST || page == PG_ENV;
    int inst = inst_page ? c->inst : edit_channel_inst_index(c->song, c->channel);
    if (page == PG_PATTERN && c->pat >= 0) {
        /* The pattern's own channel is whichever channel is selected. */
        edit_status_t st = edit_pattern_set_note(c->song, c->pat, c->step, midi);
        done(c, st);
        if (st == EDIT_OK && !c->edit_down) {
            step_cell_t cell;
            int has;
            size_t total = cursor_cell(c, &cell, &has);
            size_t adv = has ? cell.span : 1;
            if (c->step + adv <= total && c->step + adv < EDIT_PAT_MAX_STEPS) c->step = (uint16_t)(c->step + adv);
            else if (c->step + 1 < EDIT_PAT_MAX_STEPS) c->step = (uint16_t)total; /* append position */
            body(c);
        }
    }
    if (inst >= 0) {
        c->audition_midi = midi;
        c->audition_inst = inst;
        c->events |= CEV_AUDITION_ON;
    } else {
        toast(c, "NO INSTRUMENT");
    }
    clamp_state(c);
}

/* ------------------------------------------------------------------------ */
/* Lifecycle                                                                 */
/* ------------------------------------------------------------------------ */

void composer_init(composer_t *c, bax_song_t *song) {
    memset(c, 0, sizeof(*c));
    c->song = song;
    nav_init(&c->nav);
    mix_reset(&c->mix);
    c->pat = -1;
    c->inst = -1;
    c->vib_eff = -1;
    c->arp_eff = -1;
    c->master = 255;
    int p = edit_channel_first_pattern(song, 0);
    if (p >= 0) c->pat = (int16_t)p;
    int i = edit_channel_inst_index(song, 0);
    if (i >= 0) c->inst = (int16_t)i;
    clamp_state(c);
    c->redraw = CW_ALL;
}

void composer_tick(composer_t *c, uint32_t now_ms) {
    c->now = now_ms;
    if (nav_tick(&c->nav, now_ms)) c->redraw |= CW_ALL;
    if (c->toast_on && (uint32_t)(now_ms - c->toast_at) >= COMPOSER_TOAST_MS) {
        c->toast_on = 0;
        c->redraw |= CW_TOAST;
    }
}

void composer_set_master(composer_t *c, uint8_t level) {
    if (c->master != level) {
        c->master = level;
        c->redraw |= CW_STATUS;
    }
}

void composer_set_playing(composer_t *c, int playing) {
    playing = playing ? 1 : 0;
    if (c->playing != playing) {
        c->playing = (uint8_t)playing;
        c->redraw |= CW_STATUS;
    }
}

void composer_message(composer_t *c, const char *text) {
    toast(c, text);
}

void composer_set_playhead(composer_t *c, uint32_t pos, uint32_t total) {
    uint32_t old_cell = c->play_total ? (c->play_pos * 24u) / c->play_total : 0;
    uint32_t new_cell = total ? (pos * 24u) / total : 0;
    c->play_pos = pos;
    c->play_total = total;
    if (old_cell != new_cell) c->redraw |= CW_STATUS;
}

size_t composer_fx_count(const bax_song_t *song) {
    return fx_list_count(song) + 4; /* NONE, named effects, NEW VIBRATO/ARPEGGIO/PORTAMENTO/BEND */
}

const char *composer_fx_name(const bax_song_t *song, size_t n) {
    static const char *const news[4] = { "NEW VIBRATO", "NEW ARPEGGIO", "NEW PORTAMENTO", "NEW BEND" };
    size_t base = fx_list_count(song);
    if (n < base) return fx_list_name(song, n);
    return (n - base) < 4 ? news[n - base] : "";
}

uint8_t composer_take_events(composer_t *c) {
    uint8_t e = c->events;
    c->events = 0;
    return e;
}

const char *composer_toast(const composer_t *c, uint32_t now_ms) {
    if (!c->toast_on) return 0;
    if ((uint32_t)(now_ms - c->toast_at) >= COMPOSER_TOAST_MS) return 0;
    return c->toast;
}
