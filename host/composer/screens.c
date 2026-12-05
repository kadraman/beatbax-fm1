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

#include "screens.h"
#include "bax_libc.h"
#include "steps.h"

/* Attribute presets. */
#define A_TITLE GRID_ATTR(GC_WHITE, GC_BLUE)
#define A_TEXT GRID_ATTR(GC_WHITE, GC_BLACK)
#define A_DIM GRID_ATTR(GC_DIM, GC_BLACK)
#define A_GREY GRID_ATTR(GC_GREY, GC_BLACK)
#define A_VALUE GRID_ATTR(GC_CYAN, GC_BLACK)
#define A_CURSOR GRID_ATTR(GC_BLACK, GC_YELLOW)
#define A_TOAST GRID_ATTR(GC_YELLOW, GC_BLACK)
#define A_GOOD GRID_ATTR(GC_GREEN, GC_BLACK)
#define A_BAD GRID_ATTR(GC_RED, GC_BLACK)
#define A_WARN GRID_ATTR(GC_ORANGE, GC_BLACK)

#define LIST_ROWS 8

static const char *voice_name(int type) {
    switch (type) {
        case BAX_VOICE_PULSE1: return "PULSE1";
        case BAX_VOICE_PULSE2: return "PULSE2";
        case BAX_VOICE_WAVE: return "WAVE";
        case BAX_VOICE_NOISE: return "NOISE";
        default: return "?";
    }
}

static int clampi(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/* Length of the first line when `t` is wrapped to `width` cells: the whole text if it
 * fits, else up to the last space that fits (or `width` for a word that is too long). */
static int wrap_cut(const char *t, int width) {
    int len = (int)strlen(t);
    if (len <= width) return len;
    for (int i = width; i > 0; i--) {
        if (t[i] == ' ') return i;
    }
    return width;
}

static void fmt_duty(int x1000, char *buf, int cap) {
    if (x1000 <= 0) {
        bax_snprintf(buf, (size_t)cap, "50%%");
    } else if (x1000 % 1000) {
        bax_snprintf(buf, (size_t)cap, "%d.%d%%", x1000 / 1000, (x1000 % 1000) / 100);
    } else {
        bax_snprintf(buf, (size_t)cap, "%d%%", x1000 / 1000);
    }
}

static const char *env_dir_name(int d) {
    return d == BAX_ENV_DIR_UP ? "UP" : (d == BAX_ENV_DIR_FLAT ? "FLAT" : "DOWN");
}

static const bax_instrument_t *inst_at(const composer_t *c, int idx) {
    if (idx < 0 || (size_t)idx >= c->song->instrument_count) return NULL;
    return &c->song->instruments[idx];
}

static const bax_pattern_t *cur_pattern(const composer_t *c) {
    if (c->pat < 0 || (size_t)c->pat >= c->song->pattern_count) return NULL;
    return &c->song->patterns[c->pat];
}

static const bax_sequence_t *chain_of(const composer_t *c, int ch, edit_status_t *st) {
    size_t idx = 0;
    edit_status_t s = edit_channel_chain(c->song, ch, &idx);
    if (st) *st = s;
    return s == EDIT_OK ? &c->song->sequences[idx] : NULL;
}

/* Note text for the cell under the cursor. Returns the cell kind or -1 for the append position. */
static int cursor_cell(const composer_t *c, step_cell_t *cell, size_t *total) {
    const bax_pattern_t *p = cur_pattern(c);
    *total = 0;
    if (!p) return -1;
    *total = steps_layout_range(p, c->step, cell, 1);
    return c->step < *total ? (int)cell->kind : -1;
}

static void cell_text(const bax_pattern_t *p, const step_cell_t *cell, char *buf, int cap) {
    switch (cell->kind) {
        case STEP_NOTE: steps_midi_name(cell->midi, buf); break;
        case STEP_HIT: bax_snprintf(buf, (size_t)cap, "%s", p->tokens[cell->tok].text); break;
        case STEP_HOLD: bax_snprintf(buf, (size_t)cap, "-"); break;
        case STEP_CONT: bax_snprintf(buf, (size_t)cap, "HELD"); break;
        default: bax_snprintf(buf, (size_t)cap, "."); break;
    }
}

/* Level of the instrument for a channel as shown on the Mix screen. */
static void mix_level(const composer_t *c, int ch, int *value, int *max) {
    int i = edit_channel_inst_index(c->song, ch);
    *value = 15;
    *max = 15;
    if (i < 0) return;
    const bax_instrument_t *in = &c->song->instruments[i];
    if (in->type == BAX_VOICE_WAVE) {
        *value = in->wave_volume;
        *max = 100;
    } else if (in->vol >= 0) {
        *value = in->vol;
    }
}

/* ------------------------------------------------------------------------ */
/* K1-K4 values                                                              */
/* ------------------------------------------------------------------------ */

static void primary_value(const composer_t *c, int idx, char *buf, int cap) {
    const bax_instrument_t *in = inst_at(c, idx);
    if (!in) {
        bax_snprintf(buf, (size_t)cap, "-");
    } else if (in->type == BAX_VOICE_WAVE) {
        bax_snprintf(buf, (size_t)cap, "%d%%", in->wave_volume);
    } else if (in->type == BAX_VOICE_NOISE) {
        bax_snprintf(buf, (size_t)cap, "%d", in->noise_width ? in->noise_width : 15);
    } else {
        fmt_duty(in->duty_x1000, buf, cap);
    }
}

static void vol_value(const composer_t *c, int idx, char *buf, int cap) {
    const bax_instrument_t *in = inst_at(c, idx);
    if (!in) {
        bax_snprintf(buf, (size_t)cap, "-");
    } else if (in->type == BAX_VOICE_WAVE) {
        bax_snprintf(buf, (size_t)cap, "%d%%", in->wave_volume);
    } else if (in->vol < 0) {
        bax_snprintf(buf, (size_t)cap, "AUTO");
    } else {
        bax_snprintf(buf, (size_t)cap, "%d", in->vol);
    }
}

static void length_value(const composer_t *c, int idx, char *buf, int cap) {
    const bax_instrument_t *in = inst_at(c, idx);
    if (!in || in->length < 0) bax_snprintf(buf, (size_t)cap, "OFF");
    else bax_snprintf(buf, (size_t)cap, "%d", in->length);
}

static void inst_name_value(const composer_t *c, int idx, char *buf, int cap) {
    const bax_instrument_t *in = inst_at(c, idx);
    bax_snprintf(buf, (size_t)cap, "%s", in ? in->name : "-");
}

static void effect_name_value(const composer_t *c, int eff, char *buf, int cap) {
    if (eff < 0 || (size_t)eff >= c->song->effect_count) bax_snprintf(buf, (size_t)cap, "NONE");
    else bax_snprintf(buf, (size_t)cap, "%s", c->song->effects[eff].name);
}

static void scale_values(const composer_t *c, const char **root, const char **mode) {
    int r = -1, m = 0;
    edit_status_t st = edit_scale_get(c->song, &r, &m);
    *root = "OFF";
    *mode = "-";
    if (st == EDIT_OK && r >= 0) {
        *root = edit_scale_root_names[r];
        *mode = edit_scale_mode_names[m];
    } else if (st == EDIT_SCALE_UNKNOWN) {
        *root = "OTHER";
        *mode = "OTHER";
    }
}

void screens_knob_value(const composer_t *c, int k, char *buf, int cap) {
    const bax_song_t *s = c->song;
    page_t page = composer_page(c);
    int idx = c->inst;
    step_cell_t cell;
    size_t total;
    int kind;
    const char *root, *mode;
    bax_snprintf(buf, (size_t)cap, "-");
    if (k < 0 || k > 3) return;

    switch (page) {
        case PG_SONG:
            if (k == 0) bax_snprintf(buf, (size_t)cap, "%d", s->bpm);
            else if (k == 1) bax_snprintf(buf, (size_t)cap, "%d", s->steps_per_bar);
            else if (k == 2) bax_snprintf(buf, (size_t)cap, "CH %d", c->channel + 1);
            else inst_name_value(c, edit_channel_inst_index(s, c->channel), buf, cap);
            break;
        case PG_PATTERN:
            kind = cursor_cell(c, &cell, &total);
            if (k == 0) {
                if (kind < 0) bax_snprintf(buf, (size_t)cap, "END");
                else cell_text(cur_pattern(c), &cell, buf, cap);
            } else if (k == 1) {
                if (kind == STEP_NOTE) bax_snprintf(buf, (size_t)cap, "%d", (int)cell.span);
            } else if (k == 2) {
                bax_snprintf(buf, (size_t)cap, "%s", cur_pattern(c) ? cur_pattern(c)->name : "-");
            } else if (kind == STEP_NOTE) {
                const char *e = cur_pattern(c)->tokens[cell.tok].effect_name;
                bax_snprintf(buf, (size_t)cap, "%s", e[0] ? e : "NONE");
            }
            break;
        case PG_CHAIN: {
            edit_status_t st;
            const bax_sequence_t *sq = chain_of(c, c->channel, &st);
            if (k == 3) {
                bax_snprintf(buf, (size_t)cap, "CH %d", c->channel + 1);
            } else if (k == 2) {
                if (sq) bax_snprintf(buf, (size_t)cap, "%s", sq->name);
            } else if (sq && c->tile < sq->item_count) {
                const bax_seq_item_t *it = &sq->items[c->tile];
                if (k == 0) bax_snprintf(buf, (size_t)cap, "%s", it->pattern_name);
                else bax_snprintf(buf, (size_t)cap, "%d", it->oct_offset);
            }
            break;
        }
        case PG_INSTRUMENT:
            if (k == 0) primary_value(c, idx, buf, cap);
            else if (k == 1) {
                if (composer_voice(c) == BAX_VOICE_WAVE) buf[0] = '\0';
                else vol_value(c, idx, buf, cap);
            } else if (k == 2) inst_name_value(c, idx, buf, cap);
            else length_value(c, idx, buf, cap);
            break;
        case PG_MIX: {
            int v, m;
            mix_level(c, c->channel, &v, &m);
            if (k == 0) bax_snprintf(buf, (size_t)cap, "%d", v);
            else if (k == 1) bax_snprintf(buf, (size_t)cap, "%s", (c->mix.mute >> c->channel) & 1 ? "MUTED" : "ON");
            else if (k == 2) bax_snprintf(buf, (size_t)cap, "%s", (c->mix.solo >> c->channel) & 1 ? "SOLO" : "OFF");
            else bax_snprintf(buf, (size_t)cap, "CH %d", c->channel + 1);
            break;
        }
        case PG_INST_LIST:
            if (k == 0) inst_name_value(c, idx, buf, cap);
            else if (k == 1) primary_value(c, idx, buf, cap);
            else if (k == 2) vol_value(c, idx, buf, cap);
            else bax_snprintf(buf, (size_t)cap, "CH %d", c->channel + 1);
            break;
        case PG_ENV: {
            const bax_instrument_t *in = inst_at(c, idx);
            if (k == 3) {
                buf[0] = '\0';
            } else if (in && in->type == BAX_VOICE_WAVE) {
                if (k == 0) bax_snprintf(buf, (size_t)cap, "%d=%d", c->wave_cursor, edit_inst_get(s, (size_t)idx, IP_WAVE_SAMPLE, c->wave_cursor));
                else if (k == 1) bax_snprintf(buf, (size_t)cap, "%d%%", in->wave_volume);
                else bax_snprintf(buf, (size_t)cap, "%s", edit_wave_preset_names[c->wave_preset % EDIT_WAVE_PRESETS]);
            } else if (in && (in->type != BAX_VOICE_UNKNOWN)) {
                int v;
                if (k == 0) {
                    v = edit_inst_get(s, (size_t)idx, IP_ENV_LEVEL, 0);
                    bax_snprintf(buf, (size_t)cap, "%d", v);
                } else if (k == 1) {
                    v = edit_inst_get(s, (size_t)idx, IP_ENV_DIR, 0);
                    bax_snprintf(buf, (size_t)cap, "%s", env_dir_name(v));
                } else {
                    v = edit_inst_get(s, (size_t)idx, IP_ENV_PERIOD, 0);
                    bax_snprintf(buf, (size_t)cap, "%d", v);
                }
            }
            break;
        }
        case PG_LFO:
            if (k == 3) {
                effect_name_value(c, c->vib_eff, buf, cap);
            } else if (c->vib_eff >= 0) {
                int v = edit_vib_get(s, (size_t)c->vib_eff, k);
                if (k == 2) bax_snprintf(buf, (size_t)cap, "%s", v >= 0 && v < EDIT_VIB_WAVES ? edit_vib_wave_names[v] : "-");
                else bax_snprintf(buf, (size_t)cap, "%d", v);
            }
            break;
        case PG_FX: {
            if (k == 0) {
                const char *n = composer_fx_name(s, c->fx_pick);
                bax_snprintf(buf, (size_t)cap, "%s", n[0] ? n : "NONE");
            } else if (k == 1) {
                bax_snprintf(buf, (size_t)cap, "%d", (int)c->step + 1);
            } else if (k == 2) {
                bax_snprintf(buf, (size_t)cap, "%s", cur_pattern(c) ? cur_pattern(c)->name : "-");
            } else {
                kind = cursor_cell(c, &cell, &total);
                if (kind == STEP_NOTE) steps_midi_name(cell.midi, buf);
            }
            break;
        }
        case PG_ARP:
            if (k == 3) {
                effect_name_value(c, c->arp_eff, buf, cap);
            } else if (c->arp_eff >= 0) {
                int v = edit_arp_get(s, (size_t)c->arp_eff, k);
                if (k == 2 && v == 0) bax_snprintf(buf, (size_t)cap, "OFF");
                else bax_snprintf(buf, (size_t)cap, "%d", v);
            }
            break;
        case PG_SCALE:
        case PG_GLOBAL: {
            scale_values(c, &root, &mode);
            int which = page == PG_SCALE ? k : (k + 2) & 3; /* mirrors scale_global_knob */
            if (which == 0) bax_snprintf(buf, (size_t)cap, "%s", root);
            else if (which == 1) bax_snprintf(buf, (size_t)cap, "%s", mode);
            else if (which == 2) bax_snprintf(buf, (size_t)cap, "%d", s->bpm);
            else bax_snprintf(buf, (size_t)cap, "%d", s->steps_per_bar);
            break;
        }
        default:
            break;
    }
}

/* ------------------------------------------------------------------------ */
/* Frame: title, knob strip, message line                                   */
/* ------------------------------------------------------------------------ */

static void draw_title(const composer_t *c, grid_t *g, const char *title) {
    grid_fill(g, 0, 0, GRID_COLS, ' ', A_TITLE);
    grid_field(g, 0, 0, 11, title, A_TITLE);
    if (c->edit_down) grid_field(g, 11, 0, 4, "EDIT", GRID_ATTR(GC_BLACK, GC_ORANGE));
    char oct[8];
    bax_snprintf(oct, sizeof(oct), "O%s%d", c->octave < 0 ? "-" : "+", c->octave < 0 ? -c->octave : c->octave);
    grid_field(g, 16, 0, 3, oct, A_TITLE);
    if (c->playing) grid_field(g, 20, 0, 4, "PLAY", GRID_ATTR(GC_GREEN, GC_BLUE));
    else grid_field(g, 20, 0, 4, "STOP", GRID_ATTR(GC_GREY, GC_BLUE));
}

static void draw_knobs(const composer_t *c, grid_t *g) {
    page_t page = composer_page(c);
    int voice = composer_voice(c);
    for (int k = 0; k < 4; k++) {
        int row = SCREEN_KNOB_FIRST_ROW + k;
        char val[24];
        screens_knob_value(c, k, val, sizeof(val));
        grid_put(g, 0, row, 'K', A_GREY);
        grid_put(g, 1, row, (uint8_t)('1' + k), A_GREY);
        grid_field(g, 3, row, 11, ctl_knob_label(page, k, voice), A_TEXT);
        grid_field_right(g, 14, row, 10, val, A_VALUE);
    }
}

static void draw_message(const composer_t *c, grid_t *g, uint32_t now_ms, const char *hint) {
    const char *t = composer_toast(c, now_ms);
    grid_fill(g, 0, SCREEN_MESSAGE_ROW, GRID_COLS, ' ', A_TEXT);
    grid_fill(g, 0, SCREEN_MESSAGE_ROW + 1, GRID_COLS, ' ', A_TEXT);
    if (!t) {
        grid_field(g, 0, SCREEN_MESSAGE_ROW, GRID_COLS, hint, A_DIM);
        return;
    }
    int len = (int)strlen(t);
    int cut = wrap_cut(t, GRID_COLS);
    char first[GRID_COLS + 1];
    memcpy(first, t, (size_t)cut);
    first[cut] = '\0';
    grid_field(g, 0, SCREEN_MESSAGE_ROW, GRID_COLS, first, A_TOAST);
    if (cut < len) {
        const char *rest = t + cut + (t[cut] == ' ' ? 1 : 0);
        grid_field(g, 0, SCREEN_MESSAGE_ROW + 1, GRID_COLS, rest, A_TOAST);
    } else if (c->status[0] != '\0') {
        grid_field_right(g, 0, SCREEN_MESSAGE_ROW + 1, GRID_COLS, c->status, A_DIM);
    }
}

/* ------------------------------------------------------------------------ */
/* Bodies                                                                    */
/* ------------------------------------------------------------------------ */

static void draw_level_cells(grid_t *g, int col, int row_top, int level, uint8_t attr) {
    /* Two stacked cells show 0..16 eighths: bottom cell first. */
    int bottom = level > 8 ? 8 : level;
    int top = level > 8 ? level - 8 : 0;
    grid_put(g, col, row_top + 1, bottom ? (uint8_t)(GCH_BAR1 + bottom - 1) : ' ', attr);
    grid_put(g, col, row_top, top ? (uint8_t)(GCH_BAR1 + top - 1) : ' ', attr);
}

static void draw_env_graph(const composer_t *c, grid_t *g, int row, const bax_instrument_t *in) {
    int level = in->env.present ? in->env.level : 15;
    int dir = in->env.present ? (int)in->env.direction : (int)BAX_ENV_DIR_DOWN;
    int step = dir == BAX_ENV_DIR_UP ? 1 : (dir == BAX_ENV_DIR_FLAT ? 0 : -1);
    (void)c;
    grid_field(g, 0, row - 1, GRID_COLS, "ENVELOPE (COL = 1 STEP)", A_GREY);
    for (int col = 0; col < GRID_COLS; col++) {
        int l = clampi(level + step * col, 0, 15);
        draw_level_cells(g, col, row, l, A_VALUE);
    }
}

static void draw_wave_graph(const composer_t *c, grid_t *g, int row, const bax_instrument_t *in, int cursor) {
    char hdr[GRID_COLS + 1];
    bax_snprintf(hdr, sizeof(hdr), "WAVE 32 (%d-%d)", c->wave_scroll, c->wave_scroll + 15);
    grid_field(g, 0, row - 1, GRID_COLS, hdr, A_GREY);
    for (int i = 0; i < 16; i++) {
        int si = c->wave_scroll + i;
        int v = si < (int)in->wave.count ? in->wave.samples[si] : 0;
        uint8_t attr = (cursor >= 0 && si == cursor) ? A_TOAST : A_VALUE;
        draw_level_cells(g, 4 + i, row, clampi(v, 0, 15), attr);
    }
}

static void draw_song(const composer_t *c, grid_t *g) {
    const bax_song_t *s = c->song;
    char buf[40];
    bax_snprintf(buf, sizeof(buf), "BPM %d  STEPS/BAR %d", s->bpm, s->steps_per_bar);
    grid_text(g, 0, 1, buf, A_TEXT);
    const char *root, *mode;
    scale_values(c, &root, &mode);
    bax_snprintf(buf, sizeof(buf), "SCALE %s %s", root, mode);
    grid_text(g, 0, 2, buf, A_GREY);
    grid_fill(g, 0, 3, GRID_COLS, '-', A_DIM);
    uint8_t audible = composer_audible_mask(c);
    for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        int row = 4 + ch * 2;
        int sel = ch == c->channel;
        uint8_t a = sel ? A_CURSOR : A_TEXT;
        int ii = edit_channel_inst_index(s, ch);
        const bax_instrument_t *in = ii >= 0 ? &s->instruments[ii] : NULL;
        grid_fill(g, 0, row, GRID_COLS, ' ', a);
        grid_put(g, 0, row, (uint8_t)('1' + ch), a);
        grid_field(g, 2, row, 10, in ? in->name : "(NONE)", a);
        grid_field(g, 12, row, 6, in ? voice_name(in->type) : "", a);
        if (!((audible >> ch) & 1)) grid_field(g, 19, row, 5, (c->mix.mute >> ch) & 1 ? "MUTE" : "OFF", GRID_ATTR(GC_RED, sel ? GC_YELLOW : GC_BLACK));
        edit_status_t st;
        const bax_sequence_t *sq = chain_of(c, ch, &st);
        if (sq) {
            int col = grid_text(g, 2, row + 1, sq->name, A_GREY);
            col = grid_text(g, col, row + 1, ":", A_DIM);
            for (size_t i = 0; i < sq->item_count && col < GRID_COLS; i++) {
                col = grid_text(g, col + 1, row + 1, sq->items[i].raw[0] ? sq->items[i].raw : sq->items[i].pattern_name, A_GREY);
            }
        } else {
            grid_field(g, 2, row + 1, 22, edit_status_text(st), A_WARN);
        }
    }
    grid_fill(g, 0, 12, GRID_COLS, '-', A_DIM);
    if (c->play_total) {
        int per_mille = (int)((c->play_pos > c->play_total ? c->play_total : c->play_pos) * 1000u / c->play_total);
        grid_hbar(g, 0, 13, GRID_COLS, per_mille, 1000, GRID_ATTR(GC_GREEN, GC_BLACK), GRID_ATTR(GC_DIM, GC_BLACK));
    } else {
        grid_field(g, 0, 13, GRID_COLS, c->playing ? "PLAYING" : "PRESS PLAY TO HEAR IT", A_DIM);
    }
}

static int page_count_for(const composer_t *c, size_t total) {
    size_t n = steps_page_count(total);
    size_t at = steps_page_of(c->step) + 1;
    return (int)(at > n ? at : n);
}

static void draw_pattern(const composer_t *c, grid_t *g) {
    const bax_song_t *s = c->song;
    const bax_pattern_t *p = cur_pattern(c);
    char buf[40];
    int ii = edit_channel_inst_index(s, c->channel);
    bax_snprintf(buf, sizeof(buf), "CH%d %s", c->channel + 1, ii >= 0 ? s->instruments[ii].name : "(NONE)");
    grid_field(g, 0, 1, 16, buf, A_TEXT);
    if (!p) {
        grid_field(g, 0, 3, GRID_COLS, "NO PATTERN", A_WARN);
        return;
    }
    size_t first_step = steps_page_first(steps_page_of(c->step));
    step_cell_t cells[STEPS_PER_PAGE];
    size_t total = steps_layout_range(p, first_step, cells, STEPS_PER_PAGE);
    int pages = page_count_for(c, total);
    bax_snprintf(buf, sizeof(buf), "PG %d/%d", (int)steps_page_of(c->step) + 1, pages);
    grid_field_right(g, 16, 1, 8, buf, A_GREY);

    edit_status_t ed = edit_pattern_editable(s, (size_t)c->pat);
    bax_snprintf(buf, sizeof(buf), "%s %d STEPS", p->name, (int)total);
    if (ed == EDIT_OK) grid_field(g, 0, 2, GRID_COLS, buf, A_GREY);
    else grid_field(g, 0, 2, GRID_COLS, edit_status_text(ed), A_WARN);

    for (int i = 0; i < STEPS_PER_PAGE; i++) {
        size_t step = first_step + (size_t)i;
        int col = (i / 8) * 12;
        int row = 3 + (i % 8);
        int cur = step == c->step;
        uint8_t a = cur ? A_CURSOR : A_TEXT;
        grid_fill(g, col, row, 11, ' ', a);
        if (step > total) continue;
        grid_int(g, col, row, 3, (int)step + 1, cur ? A_CURSOR : A_DIM);
        if (step == total) {
            grid_put(g, col + 4, row, '+', cur ? A_CURSOR : A_DIM);
            continue;
        }
        const step_cell_t *cell = &cells[i];
        if (cell->kind == STEP_CONT) {
            grid_fill(g, col + 4, row, 4, GCH_HOLD, cur ? A_CURSOR : A_VALUE);
        } else {
            char t[16];
            cell_text(p, cell, t, sizeof(t));
            uint8_t na = cur ? A_CURSOR : (cell->kind == STEP_REST || cell->kind == STEP_HOLD ? A_DIM : A_VALUE);
            grid_field(g, col + 4, row, 4, t, na);
        }
        if (cell->flags & STEP_F_INST) grid_put(g, col + 8, row, 'I', cur ? A_CURSOR : A_WARN);
        if (cell->flags & STEP_F_VOL) grid_put(g, col + 9, row, 'V', cur ? A_CURSOR : A_WARN);
        if (cell->flags & STEP_F_FX) grid_put(g, col + 10, row, 'F', cur ? A_CURSOR : A_WARN);
    }

    step_cell_t cell;
    size_t tot;
    int kind = cursor_cell(c, &cell, &tot);
    grid_fill(g, 0, 11, GRID_COLS, '-', A_DIM);
    if (kind < 0) {
        bax_snprintf(buf, sizeof(buf), "STEP %d: END (NEW STEP)", (int)c->step + 1);
        grid_field(g, 0, 12, GRID_COLS, buf, A_TEXT);
    } else if (kind == STEP_NOTE) {
        char n[8];
        steps_midi_name(cell.midi, n);
        bax_snprintf(buf, sizeof(buf), "STEP %d: NOTE %s LEN %d", (int)c->step + 1, n, (int)cell.span);
        grid_field(g, 0, 12, GRID_COLS, buf, A_TEXT);
        const char *e = p->tokens[cell.tok].effect_name;
        bax_snprintf(buf, sizeof(buf), "EFFECT %s", e[0] ? e : "NONE");
        grid_field(g, 0, 13, GRID_COLS, buf, A_GREY);
    } else {
        static const char *const names[] = { "REST", "HOLD", "NOTE", "HIT", "HELD NOTE" };
        bax_snprintf(buf, sizeof(buf), "STEP %d: %s", (int)c->step + 1, names[cell.kind]);
        grid_field(g, 0, 12, GRID_COLS, buf, A_TEXT);
    }
}

static void draw_chain(const composer_t *c, grid_t *g) {
    const bax_song_t *s = c->song;
    char buf[48];
    int ii = edit_channel_inst_index(s, c->channel);
    edit_status_t st;
    const bax_sequence_t *sq = chain_of(c, c->channel, &st);
    bax_snprintf(buf, sizeof(buf), "CH%d %s", c->channel + 1, ii >= 0 ? s->instruments[ii].name : "(NONE)");
    grid_field(g, 0, 1, 14, buf, A_TEXT);
    if (!sq) {
        grid_field(g, 0, 3, GRID_COLS, "SEQUENCE NOT EDITABLE:", A_WARN);
        grid_field(g, 0, 4, GRID_COLS, edit_status_text(st), A_WARN);
        return;
    }
    bax_snprintf(buf, sizeof(buf), "SEQ %s", sq->name);
    grid_field_right(g, 14, 1, 10, buf, A_GREY);
    size_t per = LIST_ROWS;
    size_t page = c->tile / per;
    size_t pages = sq->item_count ? (sq->item_count + per - 1) / per : 1;
    for (size_t i = 0; i < per; i++) {
        size_t t = page * per + i;
        int row = 3 + (int)i;
        if (t >= sq->item_count) {
            if (sq->item_count == 0 && i == 0) grid_field(g, 0, row, GRID_COLS, "EMPTY: PRESS SELECT", A_DIM);
            continue;
        }
        const bax_seq_item_t *it = &sq->items[t];
        uint8_t a = t == c->tile ? A_CURSOR : A_TEXT;
        grid_fill(g, 0, row, GRID_COLS, ' ', a);
        grid_int(g, 0, row, 2, (int)t + 1, t == c->tile ? A_CURSOR : A_DIM);
        grid_field(g, 3, row, 21, it->raw[0] ? it->raw : it->pattern_name, a);
    }
    bax_snprintf(buf, sizeof(buf), "PG %d/%d  %d TILES", (int)page + 1, (int)pages, (int)sq->item_count);
    grid_fill(g, 0, 11, GRID_COLS, '-', A_DIM);
    grid_field(g, 0, 12, GRID_COLS, buf, A_GREY);
    grid_field(g, 0, 13, GRID_COLS, "SEL ADD NEXT  EDIT+SEL REMOVE", A_DIM);
}

static void draw_instrument(const composer_t *c, grid_t *g, int env_page) {
    const bax_song_t *s = c->song;
    const bax_instrument_t *in = inst_at(c, c->inst);
    char buf[40];
    if (!in) {
        grid_field(g, 0, 2, GRID_COLS, "NO INSTRUMENT", A_WARN);
        return;
    }
    bax_snprintf(buf, sizeof(buf), "%d/%d %s", c->inst + 1, (int)s->instrument_count, in->name);
    grid_field(g, 0, 1, 16, buf, A_TEXT);
    grid_field_right(g, 16, 1, 8, voice_name(in->type), A_GREY);

    char v[16];
    int row = 3;
    if (in->type == BAX_VOICE_PULSE1 || in->type == BAX_VOICE_PULSE2) {
        fmt_duty(in->duty_x1000, v, sizeof(v));
        grid_text(g, 0, row, "DUTY", A_GREY);
        grid_field_right(g, 8, row++, 6, v, A_VALUE);
    } else if (in->type == BAX_VOICE_NOISE) {
        bax_snprintf(v, sizeof(v), "%d", in->noise_width ? in->noise_width : 15);
        grid_text(g, 0, row, "WIDTH", A_GREY);
        grid_field_right(g, 8, row++, 6, v, A_VALUE);
    } else if (in->type == BAX_VOICE_WAVE) {
        bax_snprintf(v, sizeof(v), "%d%%", in->wave_volume);
        grid_text(g, 0, row, "WAVE VOL", A_GREY);
        grid_field_right(g, 8, row++, 6, v, A_VALUE);
    }
    vol_value(c, c->inst, v, sizeof(v));
    grid_text(g, 0, row, "VOLUME", A_GREY);
    grid_field_right(g, 8, row++, 6, v, A_VALUE);
    length_value(c, c->inst, v, sizeof(v));
    grid_text(g, 0, row, "LENGTH", A_GREY);
    grid_field_right(g, 8, row++, 6, v, A_VALUE);
    if (in->type != BAX_VOICE_WAVE) {
        int lv = edit_inst_get(s, (size_t)c->inst, IP_ENV_LEVEL, 0);
        int dr = edit_inst_get(s, (size_t)c->inst, IP_ENV_DIR, 0);
        int pe = edit_inst_get(s, (size_t)c->inst, IP_ENV_PERIOD, 0);
        bax_snprintf(buf, sizeof(buf), "ENV %d %s %d", lv, env_dir_name(dr), pe);
        grid_text(g, 0, row++, buf, A_GREY);
    }
    row = 9;
    if (in->type == BAX_VOICE_WAVE) draw_wave_graph(c, g, row + 1, in, env_page ? c->wave_cursor : -1);
    else draw_env_graph(c, g, row + 1, in);
    if (env_page && in->type == BAX_VOICE_WAVE) {
        grid_field(g, 0, 13, GRID_COLS, "CURSOR PICKS A SAMPLE", A_DIM);
    }
}

static void draw_mix(const composer_t *c, grid_t *g) {
    const bax_song_t *s = c->song;
    uint8_t audible = composer_audible_mask(c);
    grid_field(g, 0, 1, GRID_COLS, "MUTE/SOLO: NOT SAVED", A_DIM);
    for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        int row = 3 + ch * 2;
        int sel = ch == c->channel;
        uint8_t a = sel ? A_CURSOR : A_TEXT;
        int ii = edit_channel_inst_index(s, ch);
        const bax_instrument_t *in = ii >= 0 ? &s->instruments[ii] : NULL;
        grid_fill(g, 0, row, GRID_COLS, ' ', a);
        grid_put(g, 0, row, (uint8_t)('1' + ch), a);
        grid_field(g, 2, row, 10, in ? in->name : "(NONE)", a);
        int v, m;
        mix_level(c, ch, &v, &m);
        grid_hbar(g, 2, row + 1, 8, v, m, GRID_ATTR(GC_CYAN, GC_BLACK), GRID_ATTR(GC_DIM, GC_BLACK));
        grid_int(g, 11, row + 1, 3, v, A_VALUE);
        const char *st = (c->mix.solo >> ch) & 1 ? "SOLO" : ((c->mix.mute >> ch) & 1 ? "MUTE" : ((audible >> ch) & 1 ? "ON" : "OFF"));
        uint8_t sa = ((audible >> ch) & 1) ? A_GOOD : A_BAD;
        grid_field(g, 16, row + 1, 5, st, sa);
    }
}

static void draw_inst_list(const composer_t *c, grid_t *g) {
    const bax_song_t *s = c->song;
    if (s->instrument_count == 0) {
        grid_field(g, 0, 2, GRID_COLS, "NO INSTRUMENTS", A_WARN);
        return;
    }
    size_t page = (size_t)(c->inst < 0 ? 0 : c->inst) / LIST_ROWS;
    for (size_t i = 0; i < LIST_ROWS; i++) {
        size_t n = page * LIST_ROWS + i;
        int row = 2 + (int)i;
        if (n >= s->instrument_count) break;
        const bax_instrument_t *in = &s->instruments[n];
        uint8_t a = (int)n == c->inst ? A_CURSOR : A_TEXT;
        grid_fill(g, 0, row, GRID_COLS, ' ', a);
        grid_field(g, 1, row, 11, in->name, a);
        grid_field(g, 12, row, 6, voice_name(in->type), (int)n == c->inst ? A_CURSOR : A_GREY);
        for (int ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
            if (edit_channel_inst_index(s, ch) == (int)n) {
                char t[8];
                bax_snprintf(t, sizeof(t), "CH%d", ch + 1);
                grid_field(g, 20, row, 4, t, (int)n == c->inst ? A_CURSOR : A_GOOD);
                break;
            }
        }
    }
    grid_fill(g, 0, 11, GRID_COLS, '-', A_DIM);
    grid_field(g, 0, 12, GRID_COLS, "SELECT: USE ON CHANNEL", A_DIM);
}

static void draw_lfo(const composer_t *c, grid_t *g) {
    const bax_song_t *s = c->song;
    if (c->vib_eff < 0) {
        grid_field(g, 0, 2, GRID_COLS, "NO VIBRATO EFFECT", A_WARN);
        grid_field(g, 0, 3, GRID_COLS, "PRESS SELECT TO ADD ONE", A_DIM);
        return;
    }
    char buf[24];
    grid_field(g, 0, 1, GRID_COLS, s->effects[c->vib_eff].name, A_TEXT);
    int d = edit_vib_get(s, (size_t)c->vib_eff, 0);
    int r = edit_vib_get(s, (size_t)c->vib_eff, 1);
    int w = edit_vib_get(s, (size_t)c->vib_eff, 2);
    grid_text(g, 0, 3, "DEPTH", A_GREY);
    grid_hbar(g, 7, 3, 12, d, 15, GRID_ATTR(GC_CYAN, GC_BLACK), GRID_ATTR(GC_DIM, GC_BLACK));
    grid_int(g, 20, 3, 3, d, A_VALUE);
    grid_text(g, 0, 5, "RATE", A_GREY);
    grid_hbar(g, 7, 5, 12, r, 15, GRID_ATTR(GC_CYAN, GC_BLACK), GRID_ATTR(GC_DIM, GC_BLACK));
    grid_int(g, 20, 5, 3, r, A_VALUE);
    bax_snprintf(buf, sizeof(buf), "WAVE %s", w >= 0 && w < EDIT_VIB_WAVES ? edit_vib_wave_names[w] : "-");
    grid_text(g, 0, 7, buf, A_GREY);
}

static void draw_arp(const composer_t *c, grid_t *g) {
    const bax_song_t *s = c->song;
    if (c->arp_eff < 0) {
        grid_field(g, 0, 2, GRID_COLS, "NO ARPEGGIO EFFECT", A_WARN);
        grid_field(g, 0, 3, GRID_COLS, "PRESS SELECT TO ADD ONE", A_DIM);
        return;
    }
    grid_field(g, 0, 1, GRID_COLS, s->effects[c->arp_eff].name, A_TEXT);
    for (int k = 0; k < 3; k++) {
        char val[16], label[16];
        int v = edit_arp_get(s, (size_t)c->arp_eff, k);
        if (k == 2 && v == 0) bax_snprintf(val, sizeof(val), "OFF");
        else bax_snprintf(val, sizeof(val), "+%d", v);
        bax_snprintf(label, sizeof(label), "SEMI %d", k + 1);
        grid_text(g, 0, 3 + k * 2, label, A_GREY);
        grid_field_right(g, 10, 3 + k * 2, 6, val, A_VALUE);
    }
}

static void draw_fx(const composer_t *c, grid_t *g) {
    const bax_song_t *s = c->song;
    size_t n = composer_fx_count(s);
    size_t page = c->fx_pick / LIST_ROWS;
    for (size_t i = 0; i < LIST_ROWS; i++) {
        size_t e = page * LIST_ROWS + i;
        if (e >= n) break;
        const char *name = composer_fx_name(s, e);
        uint8_t a = e == c->fx_pick ? A_CURSOR : A_TEXT;
        grid_fill(g, 0, 2 + (int)i, GRID_COLS, ' ', a);
        grid_field(g, 1, 2 + (int)i, 22, name[0] ? name : "(NONE)", a);
    }
    char buf[40];
    const bax_pattern_t *p = cur_pattern(c);
    bax_snprintf(buf, sizeof(buf), "APPLY TO STEP %d OF %s", (int)c->step + 1, p ? p->name : "-");
    grid_fill(g, 0, 11, GRID_COLS, '-', A_DIM);
    grid_field(g, 0, 12, GRID_COLS, buf, A_GREY);
    grid_field(g, 0, 13, GRID_COLS, "SELECT APPLIES", A_DIM);
}

static void draw_scale_global(const composer_t *c, grid_t *g, int global) {
    const char *root, *mode;
    scale_values(c, &root, &mode);
    char buf[40];
    int row = 2;
    if (global) {
        bax_snprintf(buf, sizeof(buf), "TEMPO %d BPM", c->song->bpm);
        grid_text(g, 0, row++, buf, A_TEXT);
        bax_snprintf(buf, sizeof(buf), "%d STEPS PER BAR", c->song->steps_per_bar);
        grid_text(g, 0, row++, buf, A_TEXT);
        bax_snprintf(buf, sizeof(buf), "CHIP %s", c->song->chip == BAX_CHIP_GAMEBOY ? "GAMEBOY" : "OTHER");
        grid_text(g, 0, row++, buf, A_GREY);
        row++;
    }
    bax_snprintf(buf, sizeof(buf), "SCALE %s %s", root, mode);
    grid_text(g, 0, row++, buf, A_TEXT);
    if (!global) grid_field(g, 0, row + 1, GRID_COLS, "SELECT: SCALE ON / OFF", A_DIM);
}

/* ------------------------------------------------------------------------ */
/* Help card                                                                 */
/* ------------------------------------------------------------------------ */

/*
 * One control = its name on one row, then its job wrapped onto up to two rows
 * (indented one cell). A control never straddles two cards: when it does not
 * fit in what is left of a card, the card is padded and the control starts the
 * next one. Nothing is truncated.
 */
typedef struct {
    char text[GRID_COLS + 1];
    uint8_t attr;
} help_row_t;

#define HELP_MAX_ROWS 128

static int help_build(page_t page, int voice, help_row_t *rows) {
    int n = 0;
    for (int line = 0; line < CTL_HELP_LINES; line++) {
        ctl_control_t ctl = ctl_help_control(line);
        ctl_job_t job = ctl_job(page, ctl);
        const char *label = job.label;
        if (ctl.kind == CTL_ENCODER && ctl.index <= ENC_K4) label = ctl_knob_label(page, ctl.index, voice);

        int len = (int)strlen(label);
        int cut = wrap_cut(label, GRID_COLS - 1);
        int need = 1 + (len > cut ? 2 : 1);
        int used = n % HELP_LINES_PER_CARD;
        if (used && used + need > HELP_LINES_PER_CARD) {
            while (n % HELP_LINES_PER_CARD) {
                rows[n].text[0] = '\0';
                rows[n].attr = A_TEXT;
                n++;
            }
        }
        if (n + 3 > HELP_MAX_ROWS) break;
        bax_snprintf(rows[n].text, sizeof(rows[n].text), "%s", ctl_control_name(ctl));
        rows[n++].attr = A_TEXT;
        int first = cut < len ? cut : len;
        rows[n].text[0] = ' ';
        memcpy(rows[n].text + 1, label, (size_t)first);
        rows[n].text[1 + first] = '\0';
        rows[n++].attr = job.unused ? A_DIM : A_VALUE;
        if (len > cut) {
            const char *rest = label + cut + (label[cut] == ' ' ? 1 : 0);
            rows[n].text[0] = ' ';
            bax_snprintf(rows[n].text + 1, sizeof(rows[n].text) - 1, "%s", rest);
            rows[n++].attr = job.unused ? A_DIM : A_VALUE;
        }
    }
    return n;
}

int help_card_count(const composer_t *c) {
    help_row_t rows[HELP_MAX_ROWS];
    int n = help_build(composer_page(c), composer_voice(c), rows);
    return (n + HELP_LINES_PER_CARD - 1) / HELP_LINES_PER_CARD;
}

static void draw_help(const composer_t *c, grid_t *g, uint32_t now_ms) {
    page_t page = composer_page(c);
    help_row_t rows[HELP_MAX_ROWS];
    int n = help_build(page, composer_voice(c), rows);
    int cards = (n + HELP_LINES_PER_CARD - 1) / HELP_LINES_PER_CARD;
    uint32_t held = now_ms - c->nav.home_down_at;
    int card = (int)((held / HELP_CARD_PAGE_MS) % (uint32_t)(cards ? cards : 1));
    char title[24];
    bax_snprintf(title, sizeof(title), "HELP: %s", nav_page_name(page));
    grid_fill(g, 0, 0, GRID_COLS, ' ', A_TITLE);
    grid_field(g, 0, 0, GRID_COLS, title, A_TITLE);
    for (int r = 0; r < HELP_LINES_PER_CARD; r++) {
        int i = card * HELP_LINES_PER_CARD + r;
        if (i >= n) break;
        grid_field(g, 0, 1 + r, GRID_COLS, rows[i].text, rows[i].attr);
    }
    char foot[GRID_COLS + 1];
    bax_snprintf(foot, sizeof(foot), "%d/%d  RELEASE HOME", card + 1, cards);
    grid_fill(g, 0, SCREEN_HELP_FOOT_ROW, GRID_COLS, ' ', A_TEXT);
    grid_field(g, 0, SCREEN_HELP_FOOT_ROW, GRID_COLS, foot, A_DIM);
}

/* ------------------------------------------------------------------------ */

void screens_render(const composer_t *c, grid_t *g, uint32_t now_ms) {
    grid_clear(g, A_TEXT);
    if (c->nav.help) {
        draw_help(c, g, now_ms);
        return;
    }
    page_t page = composer_page(c);
    draw_title(c, g, nav_page_name(page));
    switch (page) {
        case PG_SONG: draw_song(c, g); break;
        case PG_PATTERN: draw_pattern(c, g); break;
        case PG_CHAIN: draw_chain(c, g); break;
        case PG_INSTRUMENT: draw_instrument(c, g, 0); break;
        case PG_MIX: draw_mix(c, g); break;
        case PG_INST_LIST: draw_inst_list(c, g); break;
        case PG_ENV: draw_instrument(c, g, 1); break;
        case PG_LFO: draw_lfo(c, g); break;
        case PG_FX: draw_fx(c, g); break;
        case PG_ARP: draw_arp(c, g); break;
        case PG_SCALE: draw_scale_global(c, g, 0); break;
        case PG_GLOBAL: draw_scale_global(c, g, 1); break;
        default: break;
    }
    draw_knobs(c, g);
    draw_message(c, g, now_ms, "HOLD HOME FOR HELP");
}
