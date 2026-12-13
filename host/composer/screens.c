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
#include "canvas.h"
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

/* Instrument header: position, then the PAGE block when the list is longer than
 * one PAGE jump (feature 015: a jump of 8 must be visible on the panel), then
 * the instrument name. Shared by the grid preview and the device canvas. */
static void instrument_header(const composer_t *c, const bax_instrument_t *in,
                              char *buf, size_t cap) {
    int total = (int)c->song->instrument_count;
    int pages = (total + INSTR_PER_PAGE - 1) / INSTR_PER_PAGE;
    int page = (c->inst < 0 ? 0 : c->inst) / INSTR_PER_PAGE + 1;
    if (pages > 1)
        bax_snprintf(buf, cap, "%d/%d P%d/%d %s", c->inst + 1, total, page, pages, in->name);
    else
        bax_snprintf(buf, cap, "%d/%d %s", c->inst + 1, total, in->name);
}

static const bax_pattern_t *cur_pattern(const composer_t *c) {
    if (c->pat < 0 || (size_t)c->pat >= c->song->pattern_count) return NULL;
    return &c->song->patterns[c->pat];
}

static bool song_is_structured(const composer_t *c) {
    return c->song->form_count > 0 && c->song->section_count > 0 && c->song->channel_auto_form;
}

/* Control-table context (feature 013): the focused voice and the song shape, so
 * the Song screen's two maps resolve to one table (controls.c). */
static void screens_ctl_ctx(const composer_t *c, ctl_ctx_t *ctx) {
    ctx->voice = composer_voice(c);
    ctx->structured = song_is_structured(c) ? 1 : 0;
    ctx->sweep_view = c->env_sweep ? 1 : 0;
}

/* The page name that reads correctly for the current voice. The ENV screen is
 * the envelope page, but on a wave instrument it is the wave drawing screen and
 * on Pulse 1 in sweep mode it is the hardware SWEEP screen — those are not
 * envelope displays, so the title must say so. */
static const char *screen_page_title(const composer_t *c) {
    page_t page = composer_page(c);
    int v = composer_voice(c);
    if (page == PG_ENV) {
        if (v == BAX_VOICE_PULSE1 && c->env_sweep) return "SWEEP";
        if (v == BAX_VOICE_WAVE) return "WAVE";
    }
    return nav_page_name(page);
}

/* Current section (structured songs): the one selected on the Song screen. */
static const bax_section_t *cv_cur_section(const composer_t *c) {
    const bax_song_t *s = c->song;
    const bax_form_t *f;
    if (!song_is_structured(c)) return NULL;
    if (c->form_cursor < 0 || c->sec_cursor < 0) return NULL;
    f = &s->forms[c->form_cursor];
    if ((size_t)c->sec_cursor >= f->section_count) return NULL;
    return bax_song_find_section(s, f->section_names[c->sec_cursor]);
}

static const bax_section_part_t *cv_role_part(const bax_section_t *sec, int role) {
    size_t i;
    if (!sec || role < 0 || role >= EDIT_ROLE_COUNT) return NULL;
    for (i = 0; i < sec->part_count; i++)
        if (strcmp(sec->parts[i].part_name, edit_role_names[role]) == 0)
            return &sec->parts[i];
    return NULL;
}

static const bax_sequence_t *sequence_of(const composer_t *c, int ch, edit_status_t *st) {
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
    } else if (in->env.present) {
        /* Pulse/noise have no independent constant-volume register: their level
         * IS the hardware envelope's initial level (NRx2). BeatBax does not
         * render a plain vol= on these voices. */
        *value = in->env.level;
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

static void level_value(const composer_t *c, int idx, char *buf, int cap) {
    const bax_instrument_t *in = inst_at(c, idx);
    if (!in) {
        bax_snprintf(buf, (size_t)cap, "-");
    } else {
        int v = edit_inst_get(c->song, (size_t)idx, IP_ENV_LEVEL, 0);
        if (v < 0) v = 15;
        bax_snprintf(buf, (size_t)cap, "%d", v);
    }
}

/* Noise-only hardware length: -1 (OFF) or the NR41 counter 0..63. */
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
    {
        /* A knob the table marks "UNUSED HERE" shows no value (feature 015). */
        ctl_ctx_t ctx;
        screens_ctl_ctx(c, &ctx);
        if (strcmp(ctl_knob_label(page, k, &ctx), "UNUSED HERE") == 0) {
            buf[0] = '\0';
            return;
        }
    }

    switch (page) {
        case PG_SONG:
            /* Structured songs are moved by CURSOR/PAGE, so the knobs show the
             * selected tile of the role lane, the role's instrument, the tempo
             * and the form; a classic song keeps the old values. One resolver
             * serves the grid, the canvas and the docs (fixbrief RB5). */
            if (song_is_structured(c)) {
                const bax_form_t *f = (c->form_cursor >= 0) ? &s->forms[c->form_cursor] : NULL;
                if (k == 0) {
                    /* The "+" stop past the last tile is where a section is added. */
                    if (f && c->sec_cursor >= 0 && (size_t)c->sec_cursor >= f->section_count) {
                        bax_snprintf(buf, (size_t)cap, "NEW");
                    } else {
                        const bax_section_t *sec = (f && c->sec_cursor >= 0)
                            ? bax_song_find_section(s, f->section_names[c->sec_cursor]) : NULL;
                        if (sec) {
                            const bax_section_part_t *part = cv_role_part(sec, c->role_cursor);
                            int pc = part ? (int)part->pattern_count : 0;
                            if (part && c->sec_pat >= 0 && c->sec_pat < pc)
                                bax_snprintf(buf, (size_t)cap, "%s", part->patterns[c->sec_pat]);
                            else if (c->sec_pat == pc)
                                bax_snprintf(buf, (size_t)cap, "NEW");
                            else
                                bax_snprintf(buf, (size_t)cap, "(%d)", pc);
                        } else {
                            bax_snprintf(buf, (size_t)cap, "-");
                        }
                    }
                } else if (k == 1) {
                    int idx = edit_auto_form_inst_index(s, c->role_cursor);
                    if (idx >= 0 && (size_t)idx < s->instrument_count)
                        bax_snprintf(buf, (size_t)cap, "%s", s->instruments[idx].name);
                } else if (k == 2) {
                    bax_snprintf(buf, (size_t)cap, "%d", s->bpm);
                } else if (f) {
                    bax_snprintf(buf, (size_t)cap, "%s", f->name);
                }
                break;
            }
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
            } else if (c->edit_down && cur_pattern(c)) {
                /* EDIT + K4 shows the note's own instrument switch. */
                const char *own = edit_pattern_inst_at(cur_pattern(c), c->step);
                bax_snprintf(buf, (size_t)cap, "%s", own[0] ? own : "DEFAULT");
            } else if (kind == STEP_NOTE) {
                const char *e = cur_pattern(c)->tokens[cell.tok].effect_name;
                bax_snprintf(buf, (size_t)cap, "%s", e[0] ? e : "NONE");
            }
            break;
        case PG_SEQUENCE: {
            edit_status_t st;
            const bax_sequence_t *sq;
            if (k == 3) {
                bax_snprintf(buf, (size_t)cap, "CH %d", c->channel + 1);
                break;
            }
            if (song_is_structured(c)) {
                const bax_section_t *sec = cv_cur_section(c);
                const bax_section_part_t *part = cv_role_part(sec, c->channel);
                int pc = part ? (int)part->pattern_count : 0;
                if (k == 0 && part && (int)c->tile < pc)
                    bax_snprintf(buf, (size_t)cap, "%s", part->patterns[c->tile]);
                else if (k == 2)
                    bax_snprintf(buf, (size_t)cap, "%s", sec ? sec->name : "-");
                break;
            }
            sq = sequence_of(c, c->channel, &st);
            if (k == 2) {
                if (sq) bax_snprintf(buf, (size_t)cap, "%s", sq->name);
            } else if (sq && c->tile < sq->item_count) {
                const bax_seq_item_t *it = &sq->items[c->tile];
                if (k == 0) bax_snprintf(buf, (size_t)cap, "%s", it->pattern_name);
                else bax_snprintf(buf, (size_t)cap, "%d", it->oct_offset);
            }
            break;
        }
        case PG_INSTRUMENT:
            if (c->edit_down && (k == 2 || k == 3)) {
                /* EDIT re-purposes K3/K4 to RENAME/DELETE. */
                buf[0] = '\0';
                break;
            }
            if (composer_voice(c) == BAX_VOICE_WAVE) {
                const bax_instrument_t *wi = inst_at(c, idx);
                if (k == 0)
                    bax_snprintf(buf, (size_t)cap, "%d=%d", c->wave_cursor,
                                 edit_inst_get(s, (size_t)idx, IP_WAVE_SAMPLE, c->wave_cursor));
                else if (k == 1 && wi) bax_snprintf(buf, (size_t)cap, "%d%%", wi->wave_volume);
                else if (k == 2) {
                    int p = edit_wave_preset_match(s, (size_t)idx);
                    bax_snprintf(buf, (size_t)cap, "%s", p >= 0 ? edit_wave_preset_names[p] : "CUSTOM");
                }
            } else if (k == 0) primary_value(c, idx, buf, cap);
            else if (k == 1) level_value(c, idx, buf, cap);
            else if (k == 2) {
                int v = edit_inst_get(s, (size_t)idx, IP_ENV_PERIOD, 0);
                bax_snprintf(buf, (size_t)cap, "%d", v < 0 ? 0 : v);
            } else if (composer_voice(c) == BAX_VOICE_NOISE) length_value(c, idx, buf, cap);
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
        case PG_ENV: {
            const bax_instrument_t *in = inst_at(c, idx);
            if (k == 3) {
                buf[0] = '\0';
            } else if (in && in->type == BAX_VOICE_PULSE1 && c->env_sweep) {
                if (k == 0) bax_snprintf(buf, (size_t)cap, "%d", edit_inst_get(s, (size_t)idx, IP_SWEEP_TIME, 0));
                else if (k == 1) {
                    int on = edit_inst_get(s, (size_t)idx, IP_SWEEP_PRESENT, 0) > 0;
                    int dir = edit_inst_get(s, (size_t)idx, IP_SWEEP_DIR, 0);
                    bax_snprintf(buf, (size_t)cap, "%s", !on ? "OFF" : (dir == BAX_SWEEP_DIR_UP ? "UP" : "DOWN"));
                } else bax_snprintf(buf, (size_t)cap, "%d", edit_inst_get(s, (size_t)idx, IP_SWEEP_SHIFT, 0));
            } else if (in && in->type == BAX_VOICE_WAVE) {
                if (k == 0) bax_snprintf(buf, (size_t)cap, "%d=%d", c->wave_cursor, edit_inst_get(s, (size_t)idx, IP_WAVE_SAMPLE, c->wave_cursor));
                else if (k == 1) bax_snprintf(buf, (size_t)cap, "%d%%", in->wave_volume);
                else {
                    int p = edit_wave_preset_match(s, (size_t)idx);
                    bax_snprintf(buf, (size_t)cap, "%s", p >= 0 ? edit_wave_preset_names[p] : "CUSTOM");
                }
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
        case PG_GLOBAL: {
            scale_values(c, &root, &mode);
            int which = (k + 2) & 3; /* tempo, steps per bar, root, mode */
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

/* Title bar, cell-grid twin of cv_title(): page name, EDIT, octave, transport.
 * Same words as the canvas bar (the grid has no shapes, so it is the text-only
 * view of it that docs/ui/screens.md is generated from). Columns: name 0-9,
 * EDIT 10-13, octave 14-18, transport 20-23. "OCT" is spelled out because the
 * font's 'O' and '0' are hard to tell apart at one glyph per cell. */
static void draw_title(const composer_t *c, grid_t *g, const char *title) {
    grid_fill(g, 0, 0, GRID_COLS, ' ', A_TITLE);
    grid_field(g, 0, 0, 10, title, A_TITLE);
    if (c->edit_down) grid_field(g, 10, 0, 4, "EDIT", GRID_ATTR(GC_BLACK, GC_ORANGE));
    char oct[8];
    bax_snprintf(oct, sizeof(oct), "OCT%s%d", c->octave < 0 ? "-" : "+", c->octave < 0 ? -c->octave : c->octave);
    grid_field(g, 14, 0, 5, oct, A_TITLE);
    if (c->playing) grid_field(g, 20, 0, 4, "PLAY", GRID_ATTR(GC_GREEN, GC_BLUE));
    else grid_field(g, 20, 0, 4, "STOP", GRID_ATTR(GC_GREY, GC_BLUE));
}

static void draw_knobs(const composer_t *c, grid_t *g) {
    page_t page = composer_page(c);
    ctl_ctx_t ctx;
    screens_ctl_ctx(c, &ctx);
    for (int k = 0; k < 4; k++) {
        int row = SCREEN_KNOB_FIRST_ROW + k;
        char val[24];
        screens_knob_value(c, k, val, sizeof(val));
        grid_put(g, 0, row, 'K', A_GREY);
        grid_put(g, 1, row, (uint8_t)('1' + k), A_GREY);
        grid_field(g, 3, row, 11, ctl_knob_label(page, k, &ctx), A_TEXT);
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

static void draw_wave_graph(grid_t *g, int row, const bax_instrument_t *in, int cursor, int bright) {
    char hdr[GRID_COLS + 1];
    int n = (int)in->wave.count;
    int cur = cursor >= 0 ? cursor : 0;
    int start, end;
    if (n < 1 || n > BAX_MAX_WAVE_SAMPLES) n = BAX_MAX_WAVE_SAMPLES;
    if (cur > n - 1) cur = n - 1;
    /* The grid holds 16 cells, so it shows the cursor's 16-sample block on both
     * pages: otherwise K1 would edit a sample that is not drawn and the dim
     * cursor would vanish. `bright` only picks the highlight; the header names
     * the block on the ENV editor, like the canvas title does. */
    start = (cur / WAVE_SAMPLES_PER_PAGE) * WAVE_SAMPLES_PER_PAGE;
    end = start + WAVE_SAMPLES_PER_PAGE - 1;
    if (end > n - 1) end = n - 1;
    if (bright) bax_snprintf(hdr, sizeof(hdr), "WAVE %d (%d-%d)", n, start, end);
    else bax_snprintf(hdr, sizeof(hdr), "WAVE %d", n);
    grid_field(g, 0, row - 1, GRID_COLS, hdr, A_GREY);
    for (int i = 0; i < 16; i++) {
        int si = start + i;
        int v = si < n ? in->wave.samples[si] : 0;
        uint8_t attr = (cursor >= 0 && si == cursor) ? (bright ? A_TOAST : A_DIM) : A_VALUE;
        draw_level_cells(g, 4 + i, row, clampi(v, 0, 15), attr);
    }
}

/* Sweep view in the legacy preview: a rising/falling line (or OFF). */
static void draw_sweep_graph(grid_t *g, int row, const composer_t *c) {
    int on = edit_inst_get(c->song, (size_t)c->inst, IP_SWEEP_PRESENT, 0) > 0;
    int dir = edit_inst_get(c->song, (size_t)c->inst, IP_SWEEP_DIR, 0);
    int shift = edit_inst_get(c->song, (size_t)c->inst, IP_SWEEP_SHIFT, 0);
    int start = 8;
    int end = start + (dir == BAX_SWEEP_DIR_UP ? 1 : -1) * (shift > 0 ? shift : 3);
    grid_field(g, 0, row - 1, GRID_COLS, on ? "SWEEP" : "SWEEP OFF", A_GREY);
    for (int col = 0; col < GRID_COLS; col++) {
        int lv = on ? start + ((end - start) * col) / (GRID_COLS - 1) : start;
        draw_level_cells(g, col, row, clampi(lv, 0, 15), A_VALUE);
    }
}

static void draw_song(const composer_t *c, grid_t *g) {
    const bax_song_t *s = c->song;
    char buf[48];
    int row = 1;

    if (song_is_structured(c)) {
        /* Structured song: show form + section role lanes. */
        const bax_form_t *f = &s->forms[c->form_cursor];
        bax_snprintf(buf, sizeof(buf), "FORM %s", f->name);
        grid_field(g, 0, row, 16, buf, A_TEXT);
        int col = 0;
        for (size_t i = 0; i < f->section_count && col + 9 < GRID_COLS; i++) {
            const char *sn = f->section_names[i];
            char tile[10];
            size_t snlen = strlen(sn);
            if (snlen <= 8) {
                tile[0] = ' ';
                memcpy(tile + 1, sn, snlen);
                tile[snlen + 1] = '\0';
            } else {
                tile[0] = ' ';
                memcpy(tile + 1, sn, 7);
                tile[8] = '.';
                tile[9] = '\0';
            }
            uint8_t attr = (int)i == c->sec_cursor ? A_CURSOR : A_GREY;
            grid_field(g, col, row, 10, tile, attr);
            col += 10;
        }
        row = 2;
        if (f->section_count == 0) {
            grid_field(g, 0, row, GRID_COLS, "NO SECTIONS", A_WARN);
        } else if (c->sec_cursor >= 0 && (size_t)c->sec_cursor < f->section_count) {
            const char *sn = f->section_names[c->sec_cursor];
            const bax_section_t *sec = bax_song_find_section(s, sn);
            if (sec) {
                bax_snprintf(buf, sizeof(buf), "  %s:", sn);
                grid_field(g, 0, row, GRID_COLS, buf, A_GREY);
            }
        } else {
            /* The trailing "+" stop: SELECT adds the section (feature 013). */
            grid_field(g, 0, row, GRID_COLS, "  + ADD SECTION: PRESS SEL", A_CURSOR);
        }
        row = 3;
        grid_fill(g, 0, row, GRID_COLS, '-', A_DIM);
        row++;
        static const char *const role_labels[4] = { "MEL", "HARM", "BASS", "PERC" };
        for (int r = 0; r < EDIT_ROLE_COUNT; r++) {
            int lane_row = row + r * 2;
            uint8_t la = r == c->role_cursor ? A_CURSOR : A_TEXT;
            grid_fill(g, 0, lane_row, GRID_COLS, ' ', la);
            grid_field(g, 0, lane_row, 5, role_labels[r], la);
            if (c->sec_cursor >= 0 && (size_t)c->sec_cursor < f->section_count) {
                const char *sn = f->section_names[c->sec_cursor];
                const bax_section_t *sec = bax_song_find_section(s, sn);
                if (sec) {
                    /* Parts are resolved by role name: a parsed section can
                       list them in another order, or hold fewer than four. */
                    const bax_section_part_t *part = cv_role_part(sec, r);
                    int pc = part ? (int)part->pattern_count : 0;
                    int tile_col = 6;
                    for (int p = 0; p < pc && tile_col < GRID_COLS; p++) {
                        const char *pn = part->patterns[p];
                        uint8_t pa = (r == c->role_cursor && p == c->sec_pat) ? A_CURSOR : A_VALUE;
                        size_t pnlen = strlen(pn);
                        char tile[12];
                        if (pnlen <= 8) {
                            memcpy(tile, pn, pnlen);
                            tile[pnlen] = '\0';
                        } else {
                            memcpy(tile, pn, 7);
                            tile[7] = '.';
                            tile[8] = '\0';
                        }
                        tile_col += grid_text(g, tile_col, lane_row, tile, pa) + 1;
                    }
                    if (pc == 0 && r == c->role_cursor) {
                        grid_field(g, 6, lane_row, 12, "(EMPTY)", A_DIM);
                    }
                }
            }
            if (lane_row + 1 < SCREEN_BODY_FIRST_ROW + SCREEN_BODY_ROWS)
                grid_fill(g, 0, lane_row + 1, GRID_COLS, ' ', la);
        }
        row = row + EDIT_ROLE_COUNT * 2;
        grid_fill(g, 0, row, GRID_COLS, '-', A_DIM);
        if (c->play_total) {
            int per_mille = (int)((c->play_pos > c->play_total ? c->play_total : c->play_pos) * 1000u / c->play_total);
            grid_hbar(g, 0, row + 1, GRID_COLS, per_mille, 1000, GRID_ATTR(GC_GREEN, GC_BLACK), GRID_ATTR(GC_DIM, GC_BLACK));
        } else {
            grid_field(g, 0, row + 1, GRID_COLS, c->playing ? "PLAYING" : "PRESS PLAY TO HEAR IT", A_DIM);
        }
        return;
    }

    /* Classic song: notice + lane overview. */
    bax_snprintf(buf, sizeof(buf), "CLASSIC SONG  BPM %d  STEPS %d", s->bpm, s->steps_per_bar);
    grid_field(g, 0, row, GRID_COLS, buf, A_WARN);
    row++;
    const char *root, *mode;
    scale_values(c, &root, &mode);
    bax_snprintf(buf, sizeof(buf), "SCALE %s %s", root, mode);
    grid_text(g, 0, row, buf, A_GREY);
    row++;
    grid_fill(g, 0, row, GRID_COLS, '-', A_DIM);
    row++;
    uint8_t audible = composer_audible_mask(c);
    for (int ch = 0; ch < BAX_MAX_CHANNELS && row + 1 < SCREEN_BODY_FIRST_ROW + SCREEN_BODY_ROWS; ch++) {
        int sel = ch == c->channel;
        uint8_t a = sel ? A_CURSOR : A_TEXT;
        int ii = edit_channel_inst_index(s, ch);
        const bax_instrument_t *in = ii >= 0 ? &s->instruments[ii] : NULL;
        grid_fill(g, 0, row, GRID_COLS, ' ', a);
        grid_put(g, 0, row, (uint8_t)('1' + ch), a);
        grid_field(g, 2, row, 10, in ? in->name : "(NONE)", a);
        grid_field(g, 12, row, 6, in ? voice_name(in->type) : "", a);
        if (!((audible >> ch) & 1)) grid_field(g, 19, row, 5, (c->mix.mute >> ch) & 1 ? "MUTE" : "OFF", GRID_ATTR(GC_RED, sel ? GC_YELLOW : GC_BLACK));
        row++;
        edit_status_t st;
        const bax_sequence_t *sq = sequence_of(c, ch, &st);
        if (sq) {
            int col = grid_text(g, 2, row, sq->name, A_GREY);
            col = grid_text(g, col, row, ":", A_DIM);
            for (size_t i = 0; i < sq->item_count && col < GRID_COLS; i++) {
                col = grid_text(g, col + 1, row, sq->items[i].raw[0] ? sq->items[i].raw : sq->items[i].pattern_name, A_GREY);
            }
        } else {
            grid_field(g, 2, row, 22, edit_status_text(st), A_WARN);
        }
        row++;
    }
    grid_fill(g, 0, row, GRID_COLS, '-', A_DIM);
    row++;
    if (c->play_total) {
        int per_mille = (int)((c->play_pos > c->play_total ? c->play_total : c->play_pos) * 1000u / c->play_total);
        grid_hbar(g, 0, row, GRID_COLS, per_mille, 1000, GRID_ATTR(GC_GREEN, GC_BLACK), GRID_ATTR(GC_DIM, GC_BLACK));
    } else {
        grid_field(g, 0, row, GRID_COLS, c->playing ? "PLAYING" : "PRESS PLAY TO HEAR IT", A_DIM);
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

static void draw_sequence(const composer_t *c, grid_t *g) {
    const bax_song_t *s = c->song;
    char buf[48];
    int ii = edit_channel_inst_index(s, c->channel);
    edit_status_t st;
    const bax_sequence_t *sq = sequence_of(c, c->channel, &st);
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
    const bax_instrument_t *in = inst_at(c, c->inst);
    char buf[40];
    if (!in) {
        grid_field(g, 0, 2, GRID_COLS, "NO INSTRUMENT", A_WARN);
        return;
    }
    instrument_header(c, in, buf, sizeof(buf));
    grid_field(g, 0, 1, 16, buf, A_TEXT);
    grid_field_right(g, 16, 1, 8, voice_name(in->type), A_GREY);

    int row = 9;
    if (in->type == BAX_VOICE_WAVE) {
        draw_wave_graph(g, row + 1, in, c->wave_cursor, env_page);
    } else if (env_page && in->type == BAX_VOICE_PULSE1 && c->env_sweep) {
        draw_sweep_graph(g, row + 1, c);
    } else {
        draw_env_graph(c, g, row + 1, in);
    }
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

static void draw_scale_global(const composer_t *c, grid_t *g) {
    const char *root, *mode;
    scale_values(c, &root, &mode);
    char buf[40];
    int row = 2;
    bax_snprintf(buf, sizeof(buf), "TEMPO %d BPM", c->song->bpm);
    grid_text(g, 0, row++, buf, A_TEXT);
    bax_snprintf(buf, sizeof(buf), "%d STEPS PER BAR", c->song->steps_per_bar);
    grid_text(g, 0, row++, buf, A_TEXT);
    bax_snprintf(buf, sizeof(buf), "CHIP %s", c->song->chip == BAX_CHIP_GAMEBOY ? "GAMEBOY" : "OTHER");
    grid_text(g, 0, row++, buf, A_GREY);
    row++;
    bax_snprintf(buf, sizeof(buf), "SCALE %s %s", root, mode);
    grid_text(g, 0, row++, buf, A_TEXT);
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

static int help_build(page_t page, const ctl_ctx_t *ctx, help_row_t *rows) {
    int n = 0;
    for (int line = 0; line < CTL_HELP_LINES; line++) {
        ctl_control_t ctl = ctl_help_control(line);
        ctl_job_t job = ctl_job(page, ctl, ctx);
        const char *label = job.label;
        if (ctl.kind == CTL_ENCODER && ctl.index <= ENC_K4) label = ctl_knob_label(page, ctl.index, ctx);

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
    ctl_ctx_t ctx;
    screens_ctl_ctx(c, &ctx);
    int n = help_build(composer_page(c), &ctx, rows);
    return (n + HELP_LINES_PER_CARD - 1) / HELP_LINES_PER_CARD;
}

static void draw_help(const composer_t *c, grid_t *g, uint32_t now_ms) {
    page_t page = composer_page(c);
    help_row_t rows[HELP_MAX_ROWS];
    ctl_ctx_t ctx;
    screens_ctl_ctx(c, &ctx);
    int n = help_build(page, &ctx, rows);
    int cards = (n + HELP_LINES_PER_CARD - 1) / HELP_LINES_PER_CARD;
    uint32_t held = now_ms - c->nav.home_down_at;
    int card = (int)((held / HELP_CARD_PAGE_MS) % (uint32_t)(cards ? cards : 1));
    char title[24];
    bax_snprintf(title, sizeof(title), "HELP: %s", screen_page_title(c));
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
    draw_title(c, g, screen_page_title(c));
    switch (page) {
        case PG_SONG: draw_song(c, g); break;
        case PG_PATTERN: draw_pattern(c, g); break;
        case PG_SEQUENCE: draw_sequence(c, g); break;
        case PG_INSTRUMENT: draw_instrument(c, g, 0); break;
        case PG_MIX: draw_mix(c, g); break;
        case PG_ENV: draw_instrument(c, g, 1); break;
        case PG_LFO: draw_lfo(c, g); break;
        case PG_FX: draw_fx(c, g); break;
        case PG_ARP: draw_arp(c, g); break;
        case PG_GLOBAL: draw_scale_global(c, g); break;
        default: break;
    }
    draw_knobs(c, g);
    draw_message(c, g, now_ms, "HOLD HOME FOR HELP");
}
/* ------------------------------------------------------------------------ */
/* Pixel-canvas renderer (feature 005 D9)                                    */
/* ------------------------------------------------------------------------ */

#define CV_TITLE_H 20
#define CV_BODY_Y 20
#define CV_BODY_H 150
#define CV_KNOB_Y 170
#define CV_KNOB_H 48
#define CV_KNOB_ROW_H 12
#define CV_MSG_Y 218
#define CV_MSG_H 22

static uint16_t cvcol(int col) {
    return canvas_palette[(col >= 0 && col < C_COUNT) ? col : C_BLACK];
}

static int cv_channel_colour(int ch) {
    switch (ch) {
        case 0: return C_CH1;
        case 1: return C_CH2;
        case 2: return C_CH3;
        case 3: return C_CH4;
        default: return C_GREY;
    }
}

/* The knob label for a page: renamed where EDIT turns the knob into something
 * else (Pattern: EDIT+K3 rename, EDIT+K4 the note's instrument). */
static const char *cv_knob_label(const composer_t *c, int k) {
    page_t page = composer_page(c);
    ctl_ctx_t ctx;
    screens_ctl_ctx(c, &ctx);
    if (page == PG_PATTERN && c->edit_down) {
        if (k == 2) return "RENAME";
        if (k == 3) return "INSTRUMENT";
    }
    if (page == PG_INSTRUMENT && c->edit_down) {
        if (k == 2) return "RENAME";
        if (k == 3) return "DELETE";
    }
    return ctl_knob_label(page, k, &ctx);
}

/* Draw `text` at `x`, clipped to `max_w` pixels at the given scale (1 = small,
   2 = normal). Truncated text ends with '.'. Returns the x after the drawn run. */
static int cv_text_fit(canvas_t *cv, int x, int y, int max_w, const char *text, uint16_t rgb, int scale) {
    int pitch = scale * 4;
    int src = text ? (int)strlen(text) : 0;
    int maxc = max_w / pitch;
    if (maxc < 1) return x;
    if (src <= maxc) {
        if (scale == 1) canvas_text_small(cv, x, y, text, rgb);
        else canvas_text(cv, x, y, text, rgb);
        return x + src * pitch;
    }
    {
        char buf[40];
        int keep = maxc - 1;
        if (keep > (int)sizeof(buf) - 2) keep = (int)sizeof(buf) - 2;
        if (keep < 0) keep = 0;
        memcpy(buf, text, (size_t)keep);
        buf[keep] = '.';
        buf[keep + 1] = 0;
        if (scale == 1) canvas_text_small(cv, x, y, buf, rgb);
        else canvas_text(cv, x, y, buf, rgb);
        return x + (keep + 1) * pitch;
    }
}

/* Title bar: blue band, page name left, EDIT chip + octave + transport right.
 *
 * The transport is a drawn icon (play triangle / stop square) followed by the
 * word, so the state reads without memorising an abbreviation and the word
 * matches the PLAY button legend on the panel. The octave shift spells "OCT"
 * because the 3x5 font's 'O' and '0' look alike at 6 x 10 px (feature 012). */
#define CV_ICON_W 8
#define CV_ICON_H 10

/* Filled right-pointing triangle in a w x h box, widest across the middle. */
static void cv_icon_play(canvas_t *cv, int x, int y, int w, int h, uint16_t rgb) {
    int half = h / 2;
    for (int row = 0; row < h; row++) {
        int d = row < half ? row : h - 1 - row;
        int reach = half > 0 ? (d * w) / half : w - 1; /* columns on this row */
        if (reach >= w) reach = w - 1;
        canvas_fill_rect(cv, x, y + row, reach + 1, 1, rgb);
    }
}

static void cv_title(canvas_t *cv, const composer_t *c, const char *title) {
    char buf[16];
    const char *tr = c->playing ? "PLAY" : "STOP";
    uint16_t trc = c->playing ? cvcol(C_GREEN) : cvcol(C_GREY);
    int trw = (int)strlen(tr) * 8;
    int trx = CANVAS_W - trw - 4;
    int icon_x = trx - CV_ICON_W - 4;
    int ow, oct_x, chip_w, chip_x;
    bax_snprintf(buf, sizeof(buf), "OCT%c%d", c->octave < 0 ? '-' : '+',
                 c->octave < 0 ? -c->octave : c->octave);
    ow = (int)strlen(buf) * 8;
    oct_x = icon_x - ow - 8;
    chip_w = 4 * 4 + 6;          /* "EDIT" in the small font, plus padding */
    chip_x = oct_x - chip_w - 8; /* where the EDIT chip goes while held */
    canvas_fill_rect(cv, 0, 0, CANVAS_W, CV_TITLE_H, cvcol(C_BLUE));
    /* Clipped, so a longer page name can never run under the status cluster. */
    cv_text_fit(cv, 4, 5, chip_x - 8, title, cvcol(C_WHITE), 2);
    canvas_text(cv, oct_x, 5, buf, cvcol(C_WHITE));
    if (c->playing) cv_icon_play(cv, icon_x, 5, CV_ICON_W, CV_ICON_H, trc);
    else canvas_fill_rect(cv, icon_x, 6, CV_ICON_W, CV_ICON_H - 2, trc);
    canvas_text(cv, trx, 5, tr, trc);
    if (c->edit_down) {
        /* EDIT held re-purposes knobs and note keys: the bar says so, as the
           grid renderer's title bar does. */
        canvas_round_rect(cv, chip_x, 4, chip_w, 12, 3, cvcol(C_ORANGE));
        canvas_text_small(cv, chip_x + 3, 8, "EDIT", cvcol(C_BLACK));
    }
}

/* K1-K4 strip: four labelled rows with live values. Labels/values are
 * Song-specific for a structured song (section / role / pattern). */
static void cv_knobs(canvas_t *cv, const composer_t *c) {
    int modal = composer_modal(c);
    int k;
    for (k = 0; k < 4; k++) {
        int row = CV_KNOB_Y + k * CV_KNOB_ROW_H;
        char val[24], kl[8];
        const char *label;
        if (modal == COMPOSER_MODAL_RENAME) {
            /* The dialog owns the knobs: say so instead of showing the page's job. */
            static const char *const ml[4] = { "CHAR -", "POSITION", "CHAR +", "UNUSED" };
            label = ml[k];
        } else if (modal == COMPOSER_MODAL_NEW_PATTERN || modal == COMPOSER_MODAL_NEW_SECTION) {
            label = ""; /* the card carries the two answers */
        } else {
            /* One source of truth: the control table, resolved for this song's
               shape (a structured Song's strip is not the classic one). */
            label = cv_knob_label(c, k);
        }
        canvas_fill_rect(cv, 0, row, CANVAS_W, CV_KNOB_ROW_H, cvcol(C_BLACK));
        bax_snprintf(kl, sizeof(kl), "K%d", k + 1);
        canvas_text(cv, 2, row + 1, kl, cvcol(C_GREY));
        /* Label clipped to leave the value area (x >= 150) free. */
        cv_text_fit(cv, 22, row + 1, 124, label, cvcol(C_WHITE), 2);
        /* Value right-aligned in x=150..236 (small font so long names fit). A
           dialog supplies its own labels and leaves the values blank. */
        val[0] = '\0';
        if (!modal) screens_knob_value(c, k, val, sizeof(val));
        {
            /* Normal font, right-aligned. The small font was hard to read at
               arm's length on the panel (checklist-013 row 14). */
            if (val[0] != '\0') {
                int vw = (int)strlen(val) * 8;
                int vx = CANVAS_W - vw - 4;
                if (vx < 150) vx = 150;
                cv_text_fit(cv, vx, row, CANVAS_W - vx - 4, val, cvcol(C_CYAN), 2);
            }
        }
    }
}

static void cv_message(canvas_t *cv, const composer_t *c, uint32_t now_ms, const char *hint) {
    const char *t = composer_toast(c, now_ms);
    canvas_fill_rect(cv, 0, CV_MSG_Y, CANVAS_W, CV_MSG_H, cvcol(C_BLACK));
    canvas_fill_rect(cv, 0, CV_MSG_Y, CANVAS_W, 1, cvcol(C_DIM));
    if (t) canvas_text(cv, 2, CV_MSG_Y + 3, t, cvcol(C_YELLOW));
    else canvas_text(cv, 2, CV_MSG_Y + 3, hint, cvcol(C_DIM));
}
/* ------------------------------------------------------------------------ */
/* Song screen (canvas)                                                     */
/* ------------------------------------------------------------------------ */

static void cv_song(canvas_t *cv, const composer_t *c) {
    const bax_song_t *s = c->song;
    if (!song_is_structured(c)) {
        /* Classic: notice + lane overview. */
        canvas_text(cv, 4, CV_BODY_Y + 4, "CLASSIC SONG", cvcol(C_ORANGE));
        canvas_text(cv, 108, CV_BODY_Y + 4, "SEL = BUILD", cvcol(C_GREY));
        int row = CV_BODY_Y + 22;
        int ch;
        for (ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
            int y = row + ch * 30;
            int sel = ch == c->channel;
            uint16_t lane = cvcol(cv_channel_colour(ch));
            int ii = edit_channel_inst_index(s, ch);
            const bax_instrument_t *in = ii >= 0 ? &s->instruments[ii] : NULL;
            char n[4];
            canvas_round_rect(cv, 2, y, 20, 20, 3, lane);
            bax_snprintf(n, sizeof(n), "%d", ch + 1);
            canvas_text(cv, 8, y + 5, n, cvcol(C_BLACK));
            canvas_text(cv, 28, y + 5, in ? in->name : "(NONE)", cvcol(C_WHITE));
            canvas_text(cv, 118, y + 5, in ? voice_name(in->type) : "", cvcol(C_DIM));
            if (sel) canvas_stroke_rect(cv, 0, y - 2, CANVAS_W, 24, cvcol(C_WHITE));
        }
        return;
    }

    /* Structured: form + section tiles + role lanes. */
    {
        const bax_form_t *f = &s->forms[c->form_cursor];
        char buf[24];
        int ntiles, max_vis, vis, slots, tile_w, tile_y, tile_h, tx, i, first;
        int lane_y, lane_h, r;

        bax_snprintf(buf, sizeof(buf), "FORM %s", f->name);
        cv_text_fit(cv, 4, CV_BODY_Y + 2, CANVAS_W - 8, buf, cvcol(C_ACCENT), 2);

        /* Section tiles: width adapts to how many there are; names use the
         * small font so several fit and are clipped with '.' when too long. */
        ntiles = (int)f->section_count;
        max_vis = 5;
        vis = ntiles < max_vis ? ntiles : max_vis;
        /* Scroll the strip so the selected section stays visible once there are
           more sections than slots. */
        first = 0;
        if (ntiles > vis && c->sec_cursor >= vis) first = c->sec_cursor - vis + 1;
        if (first > ntiles - vis) first = ntiles - vis;
        if (first < 0) first = 0;
        slots = vis + 1; /* + the trailing "+" tile */
        tile_w = (CANVAS_W - 8) / (slots > 0 ? slots : 1) - 3;
        if (tile_w > 66) tile_w = 66;
        if (tile_w < 26) tile_w = 26;
        tile_y = CV_BODY_Y + 16;
        tile_h = 22;
        tx = 4;
        for (i = first; i < first + vis && i < ntiles; i++) {
            int sel = i == c->sec_cursor;
            uint16_t bg = sel ? cvcol(C_CH1) : cvcol(C_GREY);
            canvas_round_rect(cv, tx, tile_y, tile_w, tile_h, 4, bg);
            cv_text_fit(cv, tx + 3, tile_y + 9, tile_w - 6, f->section_names[i],
                        sel ? cvcol(C_BLACK) : cvcol(C_WHITE), 1);
            if (sel) canvas_stroke_rect(cv, tx, tile_y, tile_w, tile_h, cvcol(C_WHITE));
            tx += tile_w + 3;
        }
        if (tx + tile_w <= CANVAS_W) {
            /* The "+" stop: dim until the cursor is on it, then outlined like
               the pattern lane's append slot (SELECT adds the section). */
            int sel_add = (c->sec_cursor == ntiles);
            canvas_round_rect(cv, tx, tile_y, tile_w, tile_h, 4,
                              sel_add ? cvcol(C_CH1) : cvcol(C_DIM));
            canvas_text_small(cv, tx + tile_w / 2 - 2, tile_y + 9, "+",
                              sel_add ? cvcol(C_BLACK) : cvcol(C_GREY));
            if (sel_add) canvas_stroke_rect(cv, tx, tile_y, tile_w, tile_h, cvcol(C_WHITE));
        }

        /* Role lanes: 3 pattern-tile slots per lane, small font. */
        lane_y = tile_y + tile_h + 8;
        lane_h = 25;
        for (r = 0; r < EDIT_ROLE_COUNT; r++) {
            int y = lane_y + r * lane_h;
            int sel_role = r == c->role_cursor;
            uint16_t lane = cvcol(cv_channel_colour(r));
            int bx, slot_w, p;
            canvas_round_rect(cv, 2, y, 42, 18, 3, lane);
            canvas_text(cv, 4, y + 3, edit_role_names[r], cvcol(C_BLACK));
            slot_w = (CANVAS_W - 46) / 3 - 2;
            if (slot_w < 40) slot_w = 40;
            bx = 48;
            {
                const bax_section_t *sec = NULL;
                if (c->sec_cursor >= 0 && (size_t)c->sec_cursor < f->section_count)
                    sec = bax_song_find_section(s, f->section_names[c->sec_cursor]);
                if (sec) {
                    /* Resolved by role name (parts can be sparse or reordered),
                       and the three slots scroll so the selected tile stays
                       visible. */
                    const bax_section_part_t *part = cv_role_part(sec, r);
                    int pc = part ? (int)part->pattern_count : 0;
                    int first_p = 0;
                    if (r == c->role_cursor && pc > 3 && c->sec_pat >= 3)
                        first_p = c->sec_pat - 2;
                    int slot = 0;
                    for (p = first_p; p < pc && slot < 3 && bx + slot_w <= CANVAS_W; p++, slot++) {
                        const char *pn = part->patterns[p];
                        int sel_p = (r == c->role_cursor && p == c->sec_pat);
                        uint16_t bg = sel_p ? cvcol(C_CH3) : cvcol(C_GREY);
                        canvas_round_rect(cv, bx, y, slot_w, 18, 2, bg);
                        cv_text_fit(cv, bx + 3, y + 6, slot_w - 6, pn,
                                    sel_p ? cvcol(C_BLACK) : cvcol(C_WHITE), 1);
                        if (sel_p) canvas_stroke_rect(cv, bx, y, slot_w, 18, cvcol(C_WHITE));
                        bx += slot_w + 2;
                    }
                    /* The append position ("+" slot) is selectable, so show it
                       when the cursor is on it (as on the Pattern screen). */
                    if (r == c->role_cursor && c->sec_pat == pc && slot < 3 &&
                        bx + slot_w <= CANVAS_W) {
                        canvas_round_rect(cv, bx, y, slot_w, 18, 2, cvcol(C_DIM));
                        canvas_text_small(cv, bx + slot_w / 2 - 2, y + 6, "+", cvcol(C_GREY));
                        canvas_stroke_rect(cv, bx, y, slot_w, 18, cvcol(C_WHITE));
                    }
                    if (pc == 0 && sel_role && c->sec_pat != pc)
                        canvas_text_small(cv, 50, y + 6, "(EMPTY)", cvcol(C_DIM));
                    else if (pc > 3)
                        cv_text_fit(cv, CANVAS_W - 22, y + 6, 20, "+", cvcol(C_GREY), 1);
                } else {
                    canvas_text_small(cv, 50, y + 6, "NO SECTION", cvcol(C_DIM));
                }
            }
            if (sel_role) canvas_stroke_rect(cv, 0, y - 2, CANVAS_W, 22, cvcol(C_WHITE));
        }
    }
}
/* ------------------------------------------------------------------------ */
/* Sequence screen (canvas)                                                 */
/* ------------------------------------------------------------------------ */

static void cv_sequence(canvas_t *cv, const composer_t *c) {
    int ch;
    int structured = song_is_structured(c);
    const bax_section_t *sec = structured ? cv_cur_section(c) : NULL;
    int lane_y = CV_BODY_Y + 26;
    int lane_h = structured ? 25 : 26;

    /* Channel / role chips. */
    for (ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        int x = 4 + ch * 40;
        uint16_t chip = cvcol(cv_channel_colour(ch));
        char n[4];
        canvas_round_rect(cv, x, CV_BODY_Y + 2, 30, 18, 3, chip);
        bax_snprintf(n, sizeof(n), "%d", ch + 1);
        canvas_text(cv, x + 11, CV_BODY_Y + 5, n, cvcol(C_BLACK));
    }

    if (structured) {
        char buf[24];
        if (sec) bax_snprintf(buf, sizeof(buf), "SEC %s", sec->name);
        else bax_snprintf(buf, sizeof(buf), "NO SECTION");
        cv_text_fit(cv, 4, CV_BODY_Y + 24, CANVAS_W - 8, buf, cvcol(C_ACCENT), 1);
        lane_y = CV_BODY_Y + 34;
    }

    for (ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        int y = lane_y + ch * lane_h;
        uint16_t lane = cvcol(cv_channel_colour(ch));
        int sel = ch == c->channel;
        char n[4];
        canvas_round_rect(cv, 2, y, 24, 18, 3, lane);
        bax_snprintf(n, sizeof(n), "%d", ch + 1);
        canvas_text(cv, 9, y + 3, n, cvcol(C_BLACK));
        if (structured) {
            const bax_section_part_t *part = cv_role_part(sec, ch);
            int pc = part ? (int)part->pattern_count : 0;
            int bx = 32, slot_w = (CANVAS_W - 34) / 3 - 2, p, slot = 0;
            int first_p = 0;
            if (slot_w < 40) slot_w = 40;
            /* Three slots: scroll so the selected tile stays visible. */
            if (ch == c->channel && pc > 3 && (int)c->tile >= 3) first_p = (int)c->tile - 2;
            for (p = first_p; p < pc && slot < 3 && bx + slot_w <= CANVAS_W; p++, slot++) {
                int sel_t = (ch == c->channel && p == (int)c->tile);
                uint16_t bg = sel_t ? cvcol(C_CH3) : cvcol(C_GREY);
                canvas_round_rect(cv, bx, y, slot_w, 18, 2, bg);
                cv_text_fit(cv, bx + 3, y + 6, slot_w - 6, part->patterns[p],
                            sel_t ? cvcol(C_BLACK) : cvcol(C_WHITE), 1);
                if (sel_t) canvas_stroke_rect(cv, bx, y, slot_w, 18, cvcol(C_WHITE));
                bx += slot_w + 2;
            }
            if (pc == 0 && sel) canvas_text_small(cv, 34, y + 6, "(EMPTY)", cvcol(C_DIM));
            else if (pc > 3) cv_text_fit(cv, CANVAS_W - 16, y + 6, 14, "+", cvcol(C_GREY), 1);
        } else {
            edit_status_t st;
            const bax_sequence_t *sq = sequence_of(c, ch, &st);
            if (sq) {
                int bx = 32;
                size_t i, first_i = 0;
                /* Scroll the visible tiles so the selected one stays in view. */
                if (ch == c->channel && sq->item_count > 3 && (int)c->tile >= 3)
                    first_i = (size_t)((int)c->tile - 2);
                for (i = first_i; i < sq->item_count && bx + 52 < CANVAS_W; i++) {
                    const char *pn = sq->items[i].pattern_name;
                    int sel_t = (ch == c->channel && (int)i == c->tile);
                    uint16_t bg = sel_t ? cvcol(C_CH3) : cvcol(C_GREY);
                    canvas_round_rect(cv, bx, y, 48, 18, 2, bg);
                    cv_text_fit(cv, bx + 3, y + 6, 48 - 6, pn, sel_t ? cvcol(C_BLACK) : cvcol(C_WHITE), 1);
                    if (sel_t) canvas_stroke_rect(cv, bx, y, 48, 18, cvcol(C_WHITE));
                    bx += 52;
                }
            } else {
                canvas_text_small(cv, 34, y + 6, edit_status_text(st), cvcol(C_ORANGE));
            }
        }
        if (sel) canvas_stroke_rect(cv, 0, y - 2, CANVAS_W, 22, cvcol(C_WHITE));
    }
}

/* ------------------------------------------------------------------------ */
/* Pattern screen (canvas): 16 steps as 8 x 2                                */
/* ------------------------------------------------------------------------ */

/* A status chip: a 3x3 colour core inside a 1 px black ring. The ring is what
   makes the chip readable on a bright green note, a teal sustain or a magenta
   hit cell — a bare coloured dot disappears on green. */
static void cv_chip(canvas_t *cv, int x, int y, int col) {
    canvas_fill_rect(cv, x, y, 5, 5, cvcol(C_BLACK));
    canvas_fill_rect(cv, x + 1, y + 1, 3, 3, cvcol(col));
}

/* Fixed badge slots under a pattern cell, in this order: effect, instrument
   switch, volume override. Slots never move, so a single chip still says which
   flag it is — and a note carrying all three shows all three at once. */
#define CV_BADGE_PITCH 6
static void cv_badges(canvas_t *cv, int x, int y, uint8_t flags) {
    if (flags & STEP_F_FX)   cv_chip(cv, x, y, C_RED);
    if (flags & STEP_F_INST) cv_chip(cv, x + CV_BADGE_PITCH, y, C_WHITE);
    if (flags & STEP_F_VOL)  cv_chip(cv, x + 2 * CV_BADGE_PITCH, y, C_YELLOW);
}

/* Legend for the badge slots, so the chips are self-describing on the panel. */
static void cv_pattern_legend(canvas_t *cv, int y) {
    static const char *const label[3] = { "FX", "INST", "VOL" };
    static const int col[3] = { C_RED, C_WHITE, C_YELLOW };
    int x = 4;
    int i;
    for (i = 0; i < 3; i++) {
        cv_chip(cv, x, y, col[i]);
        x = canvas_text_small(cv, x + 7, y, label[i], cvcol(C_GREY)) + 6;
    }
}

/* Channel + the instrument the pattern will sound with, plus the PLAY scope. */
static void cv_pattern_info(canvas_t *cv, const composer_t *c, const bax_pattern_t *p) {
    char buf[48];
    const char *own = edit_pattern_inst_at(p, c->step);
    const char *inst = own[0] ? own : NULL;
    if (!inst) {
        int idx = edit_channel_inst_index(c->song, c->channel);
        if (idx >= 0 && (size_t)idx < c->song->instrument_count) inst = c->song->instruments[idx].name;
    }
    bax_snprintf(buf, sizeof(buf), "CH%d %s%s%s", c->channel + 1, inst ? inst : "NO INST",
                 composer_pattern_solo(c) ? " SOLO" : "",
                 own[0] ? " (OWN)" : "");
    canvas_text_small(cv, 4, CV_BODY_Y + 13, buf, cvcol(composer_pattern_solo(c) ? C_GREEN : C_CYAN));
}

static void cv_pattern(canvas_t *cv, const composer_t *c) {
    const bax_pattern_t *p = cur_pattern(c);
    char buf[48];
    bax_snprintf(buf, sizeof(buf), "%s", p ? p->name : "(NONE)");
    canvas_text(cv, 4, CV_BODY_Y + 1, buf, cvcol(C_WHITE));

    if (!p) {
        canvas_text(cv, 4, CV_BODY_Y + 30, "NO PATTERN", cvcol(C_ORANGE));
        canvas_text_small(cv, 4, CV_BODY_Y + 46, "K3 TURN: NEW PATTERN", cvcol(C_GREY));
        return;
    }

    cv_pattern_info(cv, c, p);

    size_t first = steps_page_first(steps_page_of(c->step));
    step_cell_t cells[STEPS_PER_PAGE];
    size_t total = steps_layout_range(p, first, cells, STEPS_PER_PAGE);

    int gx = 6, gy = CV_BODY_Y + 24, cell_w = 26, cell_h = 26;
    int i;
    for (i = 0; i < STEPS_PER_PAGE; i++) {
        size_t step = first + (size_t)i;
        int col = i % 8, row = i / 8;
        int x = gx + col * (cell_w + 2);
        int yr = gy + row * (cell_h + 2);
        int cur = step == c->step;
        const step_cell_t *cell;

        if (step > total) {
            canvas_stroke_rect(cv, x, yr, cell_w, cell_h, cvcol(C_DIM));
            continue;
        }
        if (step == total) {
            canvas_stroke_rect(cv, x, yr, cell_w, cell_h, cvcol(C_GREY));
            canvas_text_small(cv, x + cell_w / 2 - 2, yr + cell_h / 2 - 2, "+", cvcol(C_GREY));
            continue;
        }
        cell = &cells[i];
        {
            uint16_t bg, fg;
            switch (cell->kind) {
                case STEP_NOTE: bg = C_GREEN;   fg = C_BLACK; break;
                case STEP_HIT:  bg = C_MAGENTA; fg = C_BLACK; break;
                case STEP_CONT: bg = C_CH3;     fg = C_BLACK; break; /* sustained note */
                case STEP_HOLD: bg = C_GREY;    fg = C_BLACK; break;
                default:        bg = C_DIM;     fg = C_GREY;  break; /* rest */
            }
            canvas_fill_rect(cv, x + 1, yr + 1, cell_w - 2, cell_h - 2, cvcol(bg));
            if (cur) canvas_stroke_rect(cv, x, yr, cell_w, cell_h, cvcol(C_YELLOW));
            if (cell->kind == STEP_NOTE) {
                char nb[6];
                steps_midi_name(cell->midi, nb);
                canvas_text_small(cv, x + 4, yr + 5, nb, cvcol(fg));
                cv_badges(cv, x + 4, yr + 15, cell->flags);
                if (cell->span > 1) { /* length bar along the bottom edge */
                    int w = 4 + 4 * ((int)cell->span - 1);
                    if (w > cell_w - 6) w = cell_w - 6;
                    canvas_fill_rect(cv, x + 3, yr + cell_h - 4, w, 2, cvcol(fg));
                }
            } else if (cell->kind == STEP_HIT) {
                cv_text_fit(cv, x + 2, yr + 6, cell_w - 4, p->tokens[cell->tok].text, cvcol(fg), 1);
                cv_badges(cv, x + 4, yr + 15, cell->flags);
            } else if (cell->kind == STEP_CONT) {
                canvas_fill_rect(cv, x + 3, yr + cell_h / 2 - 1, cell_w - 6, 2, cvcol(C_BLACK));
            } else if (cell->kind == STEP_HOLD) {
                canvas_fill_rect(cv, x + 6, yr + cell_h / 2 - 1, cell_w - 12, 2, cvcol(C_BLACK));
            } else {
                canvas_fill_rect(cv, x + cell_w / 2 - 1, yr + cell_h / 2 - 1, 3, 3, cvcol(C_GREY));
            }
        }
    }

    /* Detail line for the cursor step. */
    {
        step_cell_t cc;
        size_t tot;
        int kind = cursor_cell(c, &cc, &tot);
        if (kind < 0) {
            bax_snprintf(buf, sizeof(buf), "STEP %d: END (NEW)", (int)c->step + 1);
            canvas_text(cv, 4, CV_BODY_Y + 98, buf, cvcol(C_WHITE));
        } else if (cc.kind == STEP_NOTE) {
            char nb[6];
            const char *fx = p->tokens[cc.tok].effect_name;
            steps_midi_name(cc.midi, nb);
            bax_snprintf(buf, sizeof(buf), "STEP %d %s LEN %d", (int)c->step + 1, nb, (int)cc.span);
            canvas_text(cv, 4, CV_BODY_Y + 98, buf, cvcol(C_WHITE));
            bax_snprintf(buf, sizeof(buf), "FX %s", fx[0] ? fx : "NONE");
            canvas_text(cv, 4, CV_BODY_Y + 110, buf, cvcol(C_GREY));
        } else if (cc.kind == STEP_HIT) {
            bax_snprintf(buf, sizeof(buf), "STEP %d HIT %s", (int)c->step + 1, p->tokens[cc.tok].text);
            canvas_text(cv, 4, CV_BODY_Y + 98, buf, cvcol(C_WHITE));
        } else {
            static const char *const kn[5] = { "REST", "HOLD", "NOTE", "HIT", "HELD" };
            bax_snprintf(buf, sizeof(buf), "STEP %d %s", (int)c->step + 1, kn[cc.kind]);
            canvas_text(cv, 4, CV_BODY_Y + 98, buf, cvcol(C_WHITE));
        }
    }

    cv_pattern_legend(cv, CV_BODY_Y + 126);
}

/* ------------------------------------------------------------------------ */
/* Instrument screen (canvas)                                              */
/* ------------------------------------------------------------------------ */

/* One phase tab above the graph: filled = the view on screen, outline = the
 * other view that SEL switches to. */
static void cv_phase_tab(canvas_t *cv, int x, int y, const char *text, int active) {
    int w = (int)strlen(text) * 12 + 8;
    canvas_fill_rect(cv, x, y, w, 17, cvcol(active ? C_ACCENT : C_BLACK));
    canvas_stroke_rect(cv, x, y, w, 17, cvcol(active ? C_ACCENT : C_DIM));
    canvas_text_header(cv, x + 4, y + 1, text, cvcol(active ? C_BLACK : C_GREY));
}

/* Instrument graph header, drawn big so it is readable on the panel. It names
 * what the box IS: the envelope, a wave, or the hardware SWEEP. On Pulse 1's
 * ENV page it is a two-tab phase indicator (ENVELOPE / SWEEP) instead of a
 * number, because the instrument header already shows `P1/2`. */
static void cv_graph_title(canvas_t *cv, const composer_t *c, const bax_instrument_t *in,
                           int gx, int title_y, int env_page, int sweep_view) {
    char buf[40];
    int n, cur;
    if (env_page && in->type == BAX_VOICE_PULSE1) {
        int x = gx + 1;
        cv_phase_tab(cv, x, title_y, "ENVELOPE", !sweep_view);
        x += (int)strlen("ENVELOPE") * 12 + 12;
        cv_phase_tab(cv, x, title_y, "SWEEP", sweep_view);
        return;
    }
    if (in->type == BAX_VOICE_WAVE) {
        n = (int)in->wave.count;
        if (n < 1) n = 1;
        if (n > BAX_MAX_WAVE_SAMPLES) n = BAX_MAX_WAVE_SAMPLES;
        cur = (int)c->wave_cursor;
        if (cur > n - 1) cur = n - 1;
        if (env_page) {
            int start = (cur / WAVE_SAMPLES_PER_PAGE) * WAVE_SAMPLES_PER_PAGE;
            int end = start + WAVE_SAMPLES_PER_PAGE - 1;
            if (end > n - 1) end = n - 1;
            bax_snprintf(buf, sizeof(buf), "WAVE %d (%d-%d)", n, start, end);
        } else {
            bax_snprintf(buf, sizeof(buf), "WAVE %d", n);
        }
    } else {
        bax_snprintf(buf, sizeof(buf), "ENVELOPE");
    }
    canvas_text_header(cv, gx + 1, title_y, buf, cvcol(C_ACCENT));
}

/* A single contextual footer under the graph. The K1-K4 strip already explains
 * what each knob does; this line says which screen to go to for WHAT the graph
 * is about, and that all edits here are live — it never repeats knob labels. */
static const char *cv_inst_footer(const composer_t *c, int env_page, int voice, int sweep_view) {
    (void)c;
    if (sweep_view) return "SEL: ENVELOPE  HOME: BACK";
    if (env_page) {
        if (voice == BAX_VOICE_PULSE1) return "SEL: SWEEP";
        return "EDITS ARE LIVE";
    }
    if (voice == BAX_VOICE_WAVE) return "ENV: WAVE";
    if (voice == BAX_VOICE_PULSE1) return "ENV: ENVELOPE  SEL: SWEEP";
    return "ENV: ENVELOPE";
}

static void cv_wave_graph(canvas_t *cv, const composer_t *c, const bax_instrument_t *in,
                          int gx, int gy, int gw, int gh, int cursor_mode) {
    int n = (int)in->wave.count;
    int cur = (int)c->wave_cursor;
    int bw, i;
    if (n < 1) n = 1;
    if (n > BAX_MAX_WAVE_SAMPLES) n = BAX_MAX_WAVE_SAMPLES;
    if (cur > n - 1) cur = n - 1;
    bw = (gw - 2) / n;
    if (bw < 2) bw = 2;
    for (i = 0; i < n; i++) {
        int v = (int)in->wave.samples[i];
        int h = (clampi(v, 0, 15) * (gh - 8)) / 15 + 2;
        int x = gx + 1 + i * bw;
        int sel = cursor_mode != 0 && i == cur;
        canvas_fill_rect(cv, x, gy + gh - 1 - h, bw - 1, h,
                         cvcol(cursor_mode == 1 && sel ? C_YELLOW : C_ACCENT));
        if (sel) canvas_stroke_rect(cv, x - 1, gy + 1, bw + 1, gh - 2,
                                    cvcol(cursor_mode == 1 ? C_WHITE : C_GREY));
    }
}

/* Pulse timbre rail: the four hardware duty stops, current one bright. */
static void cv_duty_rail(canvas_t *cv, const bax_instrument_t *in,
                         int gx, int gy, int gw, int gh) {
    int duty = in->duty_x1000 > 0 ? (int)in->duty_x1000 : 50000;
    int y = gy + gh - 6;
    int i;
    canvas_fill_rect(cv, gx + 2, y, gw - 4, 1, cvcol(C_DIM));
    for (i = 0; i < EDIT_DUTY_COUNT; i++) {
        int x = gx + 1 + ((gw - 2) * edit_duty_values[i]) / 100000;
        int cur = duty == edit_duty_values[i];
        canvas_fill_rect(cv, x, y - 2, 2, 5, cvcol(cur ? C_YELLOW : C_DIM));
    }
}

/* Noise timbre rail: the two hardware widths (7 metallic, 15 white). */
static void cv_width_rail(canvas_t *cv, const bax_instrument_t *in,
                          int gx, int gy, int gw, int gh) {
    int width = in->noise_width == 7 ? 7 : 15;
    int y = gy + gh - 6;
    int x7 = gx + 1 + (gw - 2) / 4;
    int x15 = gx + 1 + ((gw - 2) * 3) / 4;
    canvas_fill_rect(cv, gx + 2, y, gw - 4, 1, cvcol(C_DIM));
    canvas_fill_rect(cv, x7, y - 2, 2, 5, cvcol(width == 7 ? C_YELLOW : C_DIM));
    canvas_fill_rect(cv, x15, y - 2, 2, 5, cvcol(width == 15 ? C_YELLOW : C_DIM));
}

/* Envelope preview/editor for pulse/noise (the same shape on both pages). */
static void cv_env_graph(canvas_t *cv, const composer_t *c,
                         int gx, int gy, int gw, int gh) {
    int16_t pts[34];
    int lv = edit_inst_get(c->song, (size_t)c->inst, IP_ENV_LEVEL, 0);
    int dr = edit_inst_get(c->song, (size_t)c->inst, IP_ENV_DIR, 0);
    int step = dr == BAX_ENV_DIR_UP ? 1 : (dr == BAX_ENV_DIR_FLAT ? 0 : -1);
    int i;
    for (i = 0; i <= 16; i++) {
        int l = clampi(lv + step * i, 0, 15);
        pts[i * 2] = (int16_t)(gx + 2 + (i * (gw - 4)) / 16);
        pts[i * 2 + 1] = (int16_t)(gy + gh - 12 - (l * (gh - 20)) / 15);
    }
    canvas_polyline(cv, 34, pts, cvcol(C_ACCENT));
}

/* Sweep view (ENV on Pulse 1): pitch over time as a hardware sweep — a stepped
 * ladder (not an amplitude envelope), so it cannot be mistaken for one. */
static void cv_sweep_graph(canvas_t *cv, const composer_t *c,
                           int gx, int gy, int gw, int gh) {
    int on = edit_inst_get(c->song, (size_t)c->inst, IP_SWEEP_PRESENT, 0) > 0;
    int dir = edit_inst_get(c->song, (size_t)c->inst, IP_SWEEP_DIR, 0);
    int shift = edit_inst_get(c->song, (size_t)c->inst, IP_SWEEP_SHIFT, 0);
    int mid = gy + gh / 2;
    int amp = (gh - 26) / 2;
    int delta = shift > 0 ? (amp * shift) / 7 : (amp * 2) / 3;
    int i;
    canvas_fill_rect(cv, gx + 2, mid, gw - 4, 1, cvcol(C_DIM));
    if (!on) {
        canvas_text(cv, gx + 6, mid - 6, "OFF", cvcol(C_GREY));
        return;
    }
    /* Eight discrete sweep intervals: a flat segment then a vertical jump, the
     * shape a channel 1 frequency register actually produces. */
    for (i = 0; i < 8; i++) {
        int x0 = gx + 2 + (i * (gw - 4)) / 8;
        int x1 = gx + 2 + ((i + 1) * (gw - 4)) / 8;
        int d0 = (delta * i) / 8;
        int d1 = (delta * (i + 1)) / 8;
        int y0 = mid + (dir == BAX_SWEEP_DIR_UP ? -d0 : d0);
        int y1 = mid + (dir == BAX_SWEEP_DIR_UP ? -d1 : d1);
        int top = y1 < y0 ? y1 : y0;
        int bot = y1 < y0 ? y0 : y1;
        canvas_fill_rect(cv, x0, y1, x1 - x0, 2, cvcol(C_YELLOW));
        if (i > 0 && bot - top > 0)
            canvas_fill_rect(cv, x0, top, 2, bot - top, cvcol(C_ACCENT));
    }
}

static void cv_inst_graph(canvas_t *cv, const composer_t *c, const bax_instrument_t *in) {
    const int gx = 4;
    const int gy = CV_BODY_Y + 50, gw = CANVAS_W - 8, gh = 66;
    const int title_y = CV_BODY_Y + 32;
    const int footer_y = gy + gh + 4;
    int env_page = composer_page(c) == PG_ENV;
    int sweep_view = env_page && in->type == BAX_VOICE_PULSE1 && c->env_sweep;
    canvas_stroke_rect(cv, gx, gy, gw, gh, cvcol(C_DIM));
    if (in->type == BAX_VOICE_WAVE) {
        cv_wave_graph(cv, c, in, gx, gy, gw, gh, env_page ? 1 : 2);
    } else if (sweep_view) {
        cv_sweep_graph(cv, c, gx, gy, gw, gh);
    } else {
        cv_env_graph(cv, c, gx, gy, gw, gh);
        if (in->type == BAX_VOICE_NOISE) cv_width_rail(cv, in, gx, gy, gw, gh);
        else cv_duty_rail(cv, in, gx, gy, gw, gh);
    }
    cv_graph_title(cv, c, in, gx, title_y, env_page, sweep_view);
    canvas_text_header_small(cv, gx + 1, footer_y,
                             cv_inst_footer(c, env_page, in->type, sweep_view),
                             cvcol(C_WHITE));
}

static void cv_instrument(canvas_t *cv, const composer_t *c) {
    const bax_instrument_t *in = inst_at(c, c->inst);
    char buf[40];
    if (!in) {
        canvas_text(cv, 4, CV_BODY_Y + 4, "NO INSTRUMENT", cvcol(C_ORANGE));
        return;
    }
    instrument_header(c, in, buf, sizeof(buf));
    {
        const char *voice = voice_name(in->type);
        int vw = (int)strlen(voice) * 8; /* normal font pitch */
        int vx = CANVAS_W - 4 - vw;
        int hw = vx - 8 - 4;
        int hc = hw / 8;
        if (hc > 2 && (int)strlen(buf) > hc) {
            buf[hc - 2] = '.';
            buf[hc - 1] = '.';
            buf[hc] = '\0';
        }
        cv_text_fit(cv, 4, CV_BODY_Y + 2, hw, buf, cvcol(C_WHITE), 2);
        canvas_text(cv, vx, CV_BODY_Y + 2, voice, cvcol(C_DIM));
    }

    cv_inst_graph(cv, c, in);
}

/* ------------------------------------------------------------------------ */
/* Mix screen (canvas): four vertical faders                                */
/* ------------------------------------------------------------------------ */

static void cv_mix(canvas_t *cv, const composer_t *c) {
    const bax_song_t *s = c->song;
    uint8_t audible = composer_audible_mask(c);
    canvas_text(cv, 4, CV_BODY_Y + 2, "MUTE/SOLO: NOT SAVED", cvcol(C_DIM));

    int fw = 44, ch;
    for (ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        int x = 6 + ch * (fw + 8);
        int sel = ch == c->channel;
        int ii = edit_channel_inst_index(s, ch);
        const bax_instrument_t *in = ii >= 0 ? &s->instruments[ii] : NULL;
        int v, m;
        mix_level(c, ch, &v, &m);
        uint16_t fill = cvcol(cv_channel_colour(ch));

        canvas_text(cv, x, CV_BODY_Y + 14, in ? in->name : "-", cvcol(C_WHITE));

        int ty = CV_BODY_Y + 30, th = 90;
        canvas_fill_rect(cv, x, ty, fw, th, cvcol(C_DIM));
        canvas_vbar(cv, x, ty, fw, th, v, m, fill, cvcol(C_DIM));

        const char *st = (c->mix.solo >> ch) & 1 ? "SOLO"
                       : ((c->mix.mute >> ch) & 1 ? "MUTE"
                       : ((audible >> ch) & 1 ? "ON" : "OFF"));
        uint16_t sa = ((audible >> ch) & 1) ? cvcol(C_GREEN) : cvcol(C_RED);
        canvas_text(cv, x, ty + th + 4, st, sa);

        if (sel) canvas_stroke_rect(cv, x - 2, CV_BODY_Y + 10, fw + 4, th + 28, cvcol(C_WHITE));
    }
}
/* ------------------------------------------------------------------------ */
/* Effect / detail pages (canvas)                                           */
/* ------------------------------------------------------------------------ */

static void cv_lfo(canvas_t *cv, const composer_t *c) {
    const bax_song_t *s = c->song;
    if (c->vib_eff < 0) {
        canvas_text(cv, 4, CV_BODY_Y + 4, "NO VIBRATO", cvcol(C_ORANGE));
        return;
    }
    canvas_text(cv, 4, CV_BODY_Y + 2, s->effects[c->vib_eff].name, cvcol(C_WHITE));
    {
        int d = edit_vib_get(s, (size_t)c->vib_eff, 0);
        int r = edit_vib_get(s, (size_t)c->vib_eff, 1);
        int w = edit_vib_get(s, (size_t)c->vib_eff, 2);
        char buf[24];
        canvas_text(cv, 4, CV_BODY_Y + 22, "DEPTH", cvcol(C_GREY));
        canvas_hbar(cv, 60, CV_BODY_Y + 22, 120, 10, d, 15, cvcol(C_CYAN), cvcol(C_DIM));
        canvas_text(cv, 4, CV_BODY_Y + 42, "RATE", cvcol(C_GREY));
        canvas_hbar(cv, 60, CV_BODY_Y + 42, 120, 10, r, 15, cvcol(C_CYAN), cvcol(C_DIM));
        bax_snprintf(buf, sizeof(buf), "WAVE %s", w >= 0 && w < EDIT_VIB_WAVES ? edit_vib_wave_names[w] : "-");
        canvas_text(cv, 4, CV_BODY_Y + 62, buf, cvcol(C_WHITE));
    }
}

static void cv_arp(canvas_t *cv, const composer_t *c) {
    const bax_song_t *s = c->song;
    if (c->arp_eff < 0) {
        canvas_text(cv, 4, CV_BODY_Y + 4, "NO ARPEGGIO", cvcol(C_ORANGE));
        return;
    }
    canvas_text(cv, 4, CV_BODY_Y + 2, s->effects[c->arp_eff].name, cvcol(C_WHITE));
    {
        int k;
        for (k = 0; k < 3; k++) {
            int vv = edit_arp_get(s, (size_t)c->arp_eff, k);
            char lab[16], val[16];
            bax_snprintf(lab, sizeof(lab), "SEMI %d", k + 1);
            if (k == 2 && vv == 0) bax_snprintf(val, sizeof(val), "OFF");
            else bax_snprintf(val, sizeof(val), "+%d", vv);
            canvas_text(cv, 4, CV_BODY_Y + 20 + k * 20, lab, cvcol(C_GREY));
            canvas_text(cv, 120, CV_BODY_Y + 20 + k * 20, val, cvcol(C_WHITE));
        }
    }
}

static void cv_fx(canvas_t *cv, const composer_t *c) {
    const bax_song_t *s = c->song;
    size_t n = composer_fx_count(s);
    size_t page = c->fx_pick / LIST_ROWS;
    size_t i;
    for (i = 0; i < LIST_ROWS; i++) {
        size_t e = page * LIST_ROWS + i;
        if (e >= n) break;
        const char *name = composer_fx_name(s, e);
        int sel = (int)e == c->fx_pick;
        canvas_fill_rect(cv, 2, CV_BODY_Y + 4 + (int)i * 18, CANVAS_W - 4, 16,
                         sel ? cvcol(C_YELLOW) : cvcol(C_BLACK));
        canvas_text(cv, 6, CV_BODY_Y + 8 + (int)i * 18, name[0] ? name : "(NONE)",
                    sel ? cvcol(C_BLACK) : cvcol(C_WHITE));
    }
}

static void cv_global(canvas_t *cv, const composer_t *c) {
    const char *root, *mode;
    scale_values(c, &root, &mode);
    char buf[40];
    bax_snprintf(buf, sizeof(buf), "TEMPO %d BPM", c->song->bpm);
    canvas_text(cv, 4, CV_BODY_Y + 4, buf, cvcol(C_WHITE));
    bax_snprintf(buf, sizeof(buf), "%d STEPS PER BAR", c->song->steps_per_bar);
    canvas_text(cv, 4, CV_BODY_Y + 24, buf, cvcol(C_WHITE));
    bax_snprintf(buf, sizeof(buf), "CHIP GAMEBOY");
    canvas_text(cv, 4, CV_BODY_Y + 44, buf, cvcol(C_DIM));
    bax_snprintf(buf, sizeof(buf), "SCALE %s %s", root, mode);
    canvas_text(cv, 4, CV_BODY_Y + 64, buf, cvcol(C_WHITE));
}

/* ------------------------------------------------------------------------ */
/* Dispatcher                                                               */
/* ------------------------------------------------------------------------ */

/* ------------------------------------------------------------------------ */
/* Help card overlay (canvas)                                              */
/* ------------------------------------------------------------------------ */

/* A simplified single-card help overlay: the page name and the controls that
 * matter most — the four knobs first, then the buttons. One line per control so
 * the card stays legible on the panel; card paging is a follow-up. */
static void cv_help(canvas_t *cv, const composer_t *c) {
    page_t page = composer_page(c);
    char title[24];
    int y;
    int slot;
    bax_snprintf(title, sizeof(title), "HELP: %s", screen_page_title(c));
    canvas_text(cv, 4, CV_BODY_Y + 2, title, cvcol(C_YELLOW));

    y = CV_BODY_Y + 18;
    for (slot = 0; slot < 7; slot++) {
        /* Knobs first (help lines BTN_COUNT..BTN_COUNT+ENC_COUNT-1), then the
           buttons in their own order. */
        int line = slot < ENC_COUNT ? BTN_COUNT + slot : slot - ENC_COUNT;
        ctl_control_t ctl = ctl_help_control(line);
        ctl_job_t job;
        {
            ctl_ctx_t ctx;
            screens_ctl_ctx(c, &ctx);
            job = ctl_job(page, ctl, &ctx);
        }
        const char *name = ctl_control_name(ctl);
        const char *label = job.label;
        if (ctl.kind == CTL_ENCODER && ctl.index <= ENC_K4)
            label = cv_knob_label(c, ctl.index);
        canvas_text(cv, 4, y, name, cvcol(C_WHITE));
        cv_text_fit(cv, 56, y, CANVAS_W - 60, label ? label : "",
                    job.unused ? cvcol(C_DIM) : cvcol(C_CYAN), 2);
        y += 14;
    }
    {
        /* The page's extra gestures: the combos the knob labels cannot express. */
        const char *hint = "";
        int hy = CV_BODY_Y + CV_BODY_H - 26;
        switch (page) {
            case PG_PATTERN:
                canvas_text_small(cv, 4, hy, "EDIT+K3 RENAME  EDIT+K4 INSTR", cvcol(C_WHITE));
                canvas_text_small(cv, 4, hy + 10, "PLAY: THIS PATTERN", cvcol(C_WHITE));
                canvas_text_small(cv, 4, hy + 20, "K3 PAST LAST: NEW PATTERN", cvcol(C_WHITE));
                return;
            case PG_SONG:     hint = "K1 PAST LAST: NEW SEC  K3: TILE  EDIT+K3: PAT/+"; break;
            case PG_SEQUENCE: hint = "SELECT: ADD TILE"; break;
            case PG_INSTRUMENT:
                canvas_text_small(cv, 4, hy, "EDIT+K3 RENAME  EDIT+K4 DELETE  EDIT+SEL NEW", cvcol(C_WHITE));
                if (composer_voice(c) == BAX_VOICE_WAVE)
                    canvas_text_small(cv, 4, hy + 20, "EDIT+CURSOR MOVES SAMPLE", cvcol(C_WHITE));
                else
                    canvas_text_small(cv, 4, hy + 20, "CURSOR PAST LAST: NEW INSTRUMENT", cvcol(C_WHITE));
                return;
            default: break;
        }
        if (hint[0]) canvas_text_small(cv, 4, hy + 20, hint, cvcol(C_WHITE));
    }
}

/* ------------------------------------------------------------------------ */
/* Dialogs (canvas)                                                          */
/* ------------------------------------------------------------------------ */

/* A dialog card centred in the body: black card, yellow border, the question,
 * and the two buttons that answer it. */
static void cv_modal(canvas_t *cv, const composer_t *c) {
    int modal = composer_modal(c);
    int x = 12, w = CANVAS_W - 24;
    int h = (modal == COMPOSER_MODAL_NEW_INSTRUMENT) ? 104 : 86;
    int y = CV_BODY_Y + (modal == COMPOSER_MODAL_NEW_INSTRUMENT
                         ? (CV_BODY_H - h) / 2 : 34);
    int tx = x + 6;
    char buf[64];
    canvas_fill_rect(cv, x, y, w, h, cvcol(C_BLACK));
    canvas_stroke_rect(cv, x, y, w, h, cvcol(C_YELLOW));

    if (composer_modal(c) == COMPOSER_MODAL_NEW_PATTERN) {
        const char *last = "?";
        if (c->song->pattern_count > 0) last = c->song->patterns[c->song->pattern_count - 1].name;
        canvas_text(cv, tx, y + 6, "NEW PATTERN?", cvcol(C_YELLOW));
        bax_snprintf(buf, sizeof(buf), "ADDS AN EMPTY 16-STEP");
        canvas_text_small(cv, tx, y + 24, buf, cvcol(C_WHITE));
        bax_snprintf(buf, sizeof(buf), "PATTERN AFTER %s", last);
        canvas_text_small(cv, tx, y + 34, buf, cvcol(C_WHITE));
        canvas_text(cv, tx, y + 60, "SEL = YES", cvcol(C_GREEN));
        canvas_text(cv, tx + 104, y + 60, "HOME = NO", cvcol(C_GREY));
        return;
    }

    if (composer_modal(c) == COMPOSER_MODAL_PICK_PATTERN) {
        int n = (int)c->song->pattern_count + 1; /* + the NEW entry */
        int pick = (int)c->modal_caret < n ? (int)c->modal_caret : 0;
        int first = pick > 3 ? pick - 3 : 0;
        int shown = 0, i;
        canvas_text(cv, tx, y + 4, "ADD WHICH PATTERN?", cvcol(C_YELLOW));
        for (i = first; i < n && shown < 4; i++, shown++) {
            int ry = y + 20 + shown * 12;
            const char *nm = (i < (int)c->song->pattern_count) ? c->song->patterns[i].name
                                                               : "NEW PATTERN";
            if (i == pick) canvas_fill_rect(cv, tx - 3, ry - 2, w - 10, 12, cvcol(C_CH3));
            canvas_text_small(cv, tx, ry, nm, i == pick ? cvcol(C_BLACK) : cvcol(C_WHITE));
        }
        canvas_text_small(cv, tx, y + 72, "CURSOR/PAGE PICK  SEL ADD  HOME NO", cvcol(C_GREY));
        return;
    }

    if (composer_modal(c) == COMPOSER_MODAL_NEW_SECTION) {
        const bax_form_t *f = (c->form_cursor >= 0 && (size_t)c->form_cursor < c->song->form_count)
                                  ? &c->song->forms[c->form_cursor] : NULL;
        canvas_text(cv, tx, y + 6, "NEW SECTION?", cvcol(C_YELLOW));
        canvas_text_small(cv, tx, y + 24, "ADDS AN EMPTY SECTION", cvcol(C_WHITE));
        bax_snprintf(buf, sizeof(buf), "TO FORM %s (%d NOW)", f ? f->name : "?",
                     f ? (int)f->section_count : 0);
        canvas_text_small(cv, tx, y + 34, buf, cvcol(C_WHITE));
        canvas_text(cv, tx, y + 60, "SEL = YES", cvcol(C_GREEN));
        canvas_text(cv, tx + 104, y + 60, "HOME = NO", cvcol(C_GREY));
        return;
    }

    if (composer_modal(c) == COMPOSER_MODAL_PICK_WAVE) {
        int n = EDIT_WAVE_PRESETS;
        int pick = (int)c->modal_caret < n ? (int)c->modal_caret : 0;
        int first = pick > 2 ? pick - 2 : 0;
        int shown = 0, i;
        canvas_text(cv, tx, y + 4, "PICK WAVE", cvcol(C_YELLOW));
        for (i = first; i < n && shown < 3; i++, shown++) {
            int ry = y + 16 + shown * 12;
            if (i == pick) canvas_fill_rect(cv, tx - 3, ry - 2, w - 10, 12, cvcol(C_CH3));
            canvas_text_small(cv, tx, ry, edit_wave_preset_names[i],
                              i == pick ? cvcol(C_BLACK) : cvcol(C_WHITE));
        }
        /* Mini preview of the highlighted preset (32 samples). */
        for (i = 0; i < 32; i++) {
            int v = (int)edit_wave_preset_sample(pick, i);
            int h = 1 + (v * 12) / 15;
            canvas_fill_rect(cv, tx + i * 6, y + 66 - h, 5, h, cvcol(C_ACCENT));
        }
        canvas_text_small(cv, tx, y + 72, "CURSOR/PAGE PICK  SEL OK  HOME NO", cvcol(C_GREY));
        return;
    }

    if (composer_modal(c) == COMPOSER_MODAL_CONFIRM_WAVE) {
        int pick = (int)c->modal_pick < EDIT_WAVE_PRESETS ? (int)c->modal_pick : 0;
        canvas_text(cv, tx, y + 6, "REPLACE WAVE?", cvcol(C_YELLOW));
        canvas_text(cv, tx, y + 24, edit_wave_preset_names[pick], cvcol(C_WHITE));
        canvas_text_small(cv, tx, y + 40, "CURRENT EDITS WILL BE LOST", cvcol(C_ORANGE));
        canvas_text_small(cv, tx, y + 66, "SEL REPLACE   HOME KEEP", cvcol(C_WHITE));
        return;
    }

    if (composer_modal(c) == COMPOSER_MODAL_NEW_INSTRUMENT) {
        static const char *const types[4] = { "PULSE 1", "PULSE 2", "WAVE", "NOISE" };
        int pick = (int)c->modal_caret < 4 ? (int)c->modal_caret : 0;
        int i;
        canvas_text(cv, tx, y + 4, "NEW INSTRUMENT", cvcol(C_YELLOW));
        for (i = 0; i < 4; i++) {
            int ry = y + 22 + i * 14;
            canvas_fill_rect(cv, tx - 3, ry - 2, w - 10, 12,
                             cvcol(i == pick ? C_CH3 : C_BLACK));
            canvas_text_small(cv, tx, ry, types[i],
                              i == pick ? cvcol(C_BLACK) : cvcol(C_WHITE));
        }
        canvas_text_small(cv, tx, y + 82, "CURSOR/PAGE PICK  SEL CREATE  HOME NO", cvcol(C_GREY));
        return;
    }

    if (composer_modal(c) == COMPOSER_MODAL_DELETE_INSTRUMENT) {
        const bax_instrument_t *in = inst_at(c, c->inst);
        canvas_text(cv, tx, y + 6, "DELETE INSTRUMENT?", cvcol(C_ORANGE));
        canvas_text(cv, tx, y + 26, in ? in->name : "?", cvcol(C_WHITE));
        canvas_text_small(cv, tx, y + 46, "NOT REFERENCED - REMOVES IT", cvcol(C_GREY));
        canvas_text(cv, tx, y + 60, "SEL = DELETE", cvcol(C_RED));
        canvas_text(cv, tx + 104, y + 60, "HOME = KEEP", cvcol(C_GREY));
        return;
    }

    {
        const char *name = composer_modal_text(c);
        int caret = composer_modal_caret(c);
        const char *rtype = c->rename_inst ? "INSTRUMENT" : (c->rename_section ? "SECTION" : "PATTERN");
        canvas_text(cv, tx, y + 6, rtype, cvcol(C_YELLOW));
        bax_snprintf(buf, sizeof(buf), "RENAME %s", rtype);
        canvas_text(cv, tx, y + 6, buf, cvcol(C_YELLOW));
        canvas_text(cv, tx, y + 26, name, cvcol(C_WHITE));
        if (caret >= 0) canvas_stroke_rect(cv, tx + caret * 8 - 1, y + 24, 9, 12, cvcol(C_ACCENT));
        canvas_text_small(cv, tx, y + 46, "LETTERS DIGITS _", cvcol(C_GREY));
        canvas_text_small(cv, tx, y + 58, "K1/K3 CHR  K2 POS", cvcol(C_WHITE));
        canvas_text_small(cv, tx, y + 68, "SEL OK   HOME BACK", cvcol(C_WHITE));
    }
}

static void cv_body(canvas_t *cv, const composer_t *c, page_t page) {
    switch (page) {
        case PG_SONG: cv_song(cv, c); break;
        case PG_SEQUENCE: cv_sequence(cv, c); break;
        case PG_PATTERN: cv_pattern(cv, c); break;
        case PG_INSTRUMENT: cv_instrument(cv, c); break;
        case PG_MIX: cv_mix(cv, c); break;
        case PG_ENV: cv_instrument(cv, c); break;
        case PG_LFO: cv_lfo(cv, c); break;
        case PG_FX: cv_fx(cv, c); break;
        case PG_ARP: cv_arp(cv, c); break;
        case PG_GLOBAL: cv_global(cv, c); break;
        default: break;
    }
}

void screens_render_canvas(const composer_t *c, canvas_t *cv, uint32_t now_ms) {
    page_t page = composer_page(c);
    uint8_t r = c->redraw;
    int repaint_title = (r & (CW_ALL | CW_STATUS)) != 0;
    int repaint_body  = (r & (CW_ALL | CW_BODY)) != 0;
    int repaint_knobs = (r & (CW_ALL | CW_KNOBS | CW_BODY)) != 0;
    int repaint_msg   = (r & (CW_ALL | CW_TOAST)) != 0;

    if (repaint_title) {
        canvas_fill_rect(cv, 0, 0, CANVAS_W, CV_TITLE_H, cvcol(C_BLACK));
        cv_title(cv, c, screen_page_title(c));
    }
    if (repaint_body) {
        canvas_fill_rect(cv, 0, CV_BODY_Y, CANVAS_W, CV_BODY_H, cvcol(C_BLACK));
        if (c->nav.help) cv_help(cv, c);
        else if (composer_modal(c) != COMPOSER_MODAL_NONE) cv_modal(cv, c);
        else cv_body(cv, c, page);
    }
    if (repaint_knobs) {
        canvas_fill_rect(cv, 0, CV_KNOB_Y, CANVAS_W, CV_KNOB_H, cvcol(C_BLACK));
        cv_knobs(cv, c);
    }
    if (repaint_msg) {
        canvas_fill_rect(cv, 0, CV_MSG_Y, CANVAS_W, CV_MSG_H, cvcol(C_BLACK));
        cv_message(cv, c, now_ms, "HOLD HOME FOR HELP");
    }
}
