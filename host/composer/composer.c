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

static bool song_is_structured(const composer_t *c) {
    return c->song->form_count > 0 && c->song->section_count > 0 && c->song->channel_auto_form;
}

/* Index of the section currently selected on the Song screen (structured songs
   only), or -1. The Sequence screen edits this section's role-part patterns. */
static int cur_section_index(const composer_t *c) {
    const bax_song_t *s = c->song;
    const bax_form_t *f;
    const bax_section_t *sec;
    if (!song_is_structured(c)) return -1;
    if (c->form_cursor < 0 || c->sec_cursor < 0) return -1;
    f = &s->forms[c->form_cursor];
    if ((size_t)c->sec_cursor >= f->section_count) return -1;
    sec = bax_song_find_section(s, f->section_names[c->sec_cursor]);
    return sec ? (int)(sec - s->sections) : -1;
}

/* Role part (mel/harm/bass/perc) of the current section, or NULL. */
static const bax_section_part_t *cur_role_part(const composer_t *c, int role) {
    int sec_idx = cur_section_index(c);
    const bax_section_t *sec;
    size_t i;
    if (sec_idx < 0 || role < 0 || role >= EDIT_ROLE_COUNT) return NULL;
    sec = &c->song->sections[sec_idx];
    for (i = 0; i < sec->part_count; i++)
        if (strcmp(sec->parts[i].part_name, edit_role_names[role]) == 0)
            return &sec->parts[i];
    return NULL;
}

page_t composer_page(const composer_t *c) {
    return nav_page(&c->nav);
}

int composer_voice(const composer_t *c) {
    if (c->inst < 0 || (size_t)c->inst >= c->song->instrument_count) return 0;
    return (int)c->song->instruments[c->inst].type;
}

/* Context for the control tables (feature 013): the focused voice, and whether
 * the Song page is drawing the section/form builder. The Song screen has two
 * shapes and its labels/jobs differ, so every ctl_* call is resolved with this. */
static void composer_ctl_ctx(const composer_t *c, ctl_ctx_t *ctx) {
    ctx->voice = composer_voice(c);
    ctx->structured = song_is_structured(c) ? 1 : 0;
    ctx->sweep_view = c->env_sweep ? 1 : 0;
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

    if (song_is_structured(c)) {
        /* Tile is a position within the current section's role part. */
        const bax_section_part_t *part = cur_role_part(c, c->channel);
        size_t n = part ? part->pattern_count : 0;
        if (c->tile >= n) c->tile = n ? (uint16_t)(n - 1) : 0;
    } else {
        size_t seq;
        if (edit_channel_chain(s, c->channel, &seq) == EDIT_OK) {
            size_t n = s->sequences[seq].item_count;
            if (c->tile >= n) c->tile = n ? (uint16_t)(n - 1) : 0;
        } else {
            c->tile = 0;
        }
    }
    if (c->wave_cursor > 31) c->wave_cursor = 31;
    if (c->wave_scroll > 16) c->wave_scroll = 16;
    /* The wave cursor belongs to the selected wave: never leave it past the end. */
    if (c->inst >= 0 && (size_t)c->inst < s->instrument_count) {
        const bax_instrument_t *in = &s->instruments[c->inst];
        if (in->type == BAX_VOICE_WAVE && in->wave.count > 0 &&
            c->wave_cursor >= in->wave.count)
            c->wave_cursor = (uint8_t)(in->wave.count - 1);
    }
    if (c->vib_eff >= (int)s->effect_count) c->vib_eff = -1;
    if (c->arp_eff >= (int)s->effect_count) c->arp_eff = -1;
    /* Feature 012: section/form builder state. */
    if (c->form_cursor < 0 || (size_t)c->form_cursor >= s->form_count) {
        c->form_cursor = s->form_count > 0 ? 0 : -1;
    }
    if (c->form_cursor >= 0 && (size_t)c->form_cursor < s->form_count) {
        const bax_form_t *f = &s->forms[c->form_cursor];
        if (c->sec_cursor < 0 || (size_t)c->sec_cursor > f->section_count)
            c->sec_cursor = f->section_count > 0 ? 0 : -1;
        if (c->sec_cursor >= 0 && (size_t)c->sec_cursor < f->section_count) {
            const char *sn = f->section_names[c->sec_cursor];
            const bax_section_t *sec = bax_song_find_section(s, sn);
            int pc = sec ? edit_section_role_pattern_count(s, (size_t)(sec - s->sections), c->role_cursor) : 0;
            /* sec_pat may also be pc: the trailing "+" slot (append position). */
            if (c->sec_pat < -1 || c->sec_pat > pc)
                c->sec_pat = pc > 0 ? 0 : -1;
        } else {
            c->sec_pat = -1;
        }
    } else {
        c->sec_cursor = -1;
        c->sec_pat = -1;
    }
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
/* Dialogs                                                                   */
/* ------------------------------------------------------------------------ */

static void modal_open(composer_t *c, int kind) {
    c->modal = (uint8_t)kind;
    c->redraw |= CW_ALL;
}

static void modal_close(composer_t *c) {
    if (!c->modal) return;
    c->modal = COMPOSER_MODAL_NONE;
    c->modal_name[0] = '\0';
    c->modal_caret = 0;
    c->rename_section = 0;
    c->rename_inst = 0;
    c->redraw |= CW_ALL;
}

/* New instrument starts on Pulse 1; CURSOR/PAGE pick the type. */
static void modal_open_new_instrument(composer_t *c) {
    c->modal_caret = 0;
    modal_open(c, COMPOSER_MODAL_NEW_INSTRUMENT);
}

/* "Create a new pattern?" — SELECT = yes. */
static void modal_new_pattern(composer_t *c) {
    size_t idx = 0;
    edit_status_t st = edit_pattern_new(c->song, &idx);
    c->modal = COMPOSER_MODAL_NONE;
    c->modal_name[0] = '\0';
    c->redraw |= CW_ALL;
    if (st != EDIT_OK) { toast_status(c, st); return; }
    c->pat = (int16_t)idx;
    c->step = 0;
    clamp_state(c);
    done(c, EDIT_OK);
    toast(c, "NEW PATTERN CREATED");
}

/* Sequence SELECT asks which pattern to insert (feature 016): an existing one or
 * a brand-new one, instead of silently taking the next pattern. The pick lives
 * in `modal_caret` over [0..pattern_count], where pattern_count is NEW. */
static void modal_open_pick_pattern(composer_t *c) {
    int n = (int)c->song->pattern_count;
    int def = n; /* NEW when the song has no patterns yet */
    if (n > 0) {
        int cur = c->pat >= 0 ? c->pat : 0;
        def = (cur + 1) % n; /* keep the old "next pattern" default */
    }
    c->modal_caret = (uint8_t)def;
    modal_open(c, COMPOSER_MODAL_PICK_PATTERN);
}

static void modal_commit_pick_pattern(composer_t *c) {
    int pick = (int)c->modal_caret;
    size_t n = c->song->pattern_count;
    size_t pat;
    size_t pos = 0;
    size_t sec = 0;
    size_t seq = 0;
    bool structured = song_is_structured(c);
    bool created = false;
    edit_status_t st;
    c->modal = COMPOSER_MODAL_NONE;
    c->redraw |= CW_ALL;

    /* Resolve the destination first: a pick that cannot be inserted must not
     * create a pattern, or a rejected card would still change the song. */
    if (structured) {
        int s = cur_section_index(c);
        const bax_section_part_t *part;
        int pn;
        if (s < 0) { toast(c, "NO SECTION"); return; }
        sec = (size_t)s;
        part = cur_role_part(c, c->channel);
        pn = part ? (int)part->pattern_count : 0;
        pos = (pn > 0 && (int)c->tile < pn) ? (size_t)c->tile + 1 : (size_t)pn;
    } else {
        size_t count;
        st = edit_channel_chain(c->song, c->channel, &seq);
        if (st != EDIT_OK) { toast_status(c, st); return; }
        count = c->song->sequences[seq].item_count;
        pos = (count > 0 && c->tile < count) ? (size_t)c->tile + 1 : count;
    }

    if (pick >= (int)n) {
        size_t idx = 0;
        st = edit_pattern_new(c->song, &idx);
        if (st != EDIT_OK) { toast_status(c, st); return; }
        pat = idx;
        created = true;
    } else {
        pat = (size_t)pick;
    }

    if (structured) st = edit_section_insert_pattern(c->song, sec, c->channel, pos, pat);
    else st = edit_seq_insert(c->song, seq, pos, pat);

    if (st != EDIT_OK) {
        /* Nothing was inserted, so drop the pattern this commit created. */
        if (created) edit_pattern_discard(c->song, pat);
        toast_status(c, st);
        return;
    }
    c->tile = (uint16_t)pos;
    clamp_state(c);
    done(c, EDIT_OK);
}

/* "Add a section to this form?" — SELECT = yes (feature 016, same confirm-first
 * rule as the new pattern card so nothing is created by a single press). */
static void modal_new_section(composer_t *c) {
    size_t sec_idx;
    edit_status_t st;
    c->modal = COMPOSER_MODAL_NONE;
    c->redraw |= CW_ALL;
    if (!song_is_structured(c)) return;
    st = edit_section_new(c->song, &sec_idx);
    if (st == EDIT_OK)
        st = edit_form_insert(c->song, c->form_cursor,
                              c->song->forms[c->form_cursor].section_count, sec_idx);
    if (st != EDIT_OK) { toast_status(c, st); return; }
    c->sec_cursor = (int16_t)(c->song->forms[c->form_cursor].section_count - 1);
    c->sec_pat = -1;
    clamp_state(c);
    done(c, EDIT_OK);
    toast(c, "NEW SECTION ADDED");
}

/* One step through the rename character set. Characters outside it (a lower-case
 * letter from a hand-written song) uppercase on the first step. */
static char rename_cycle(char ch, int d) {
    const char *set = COMPOSER_RENAME_CHARS;
    int n = (int)strlen(set);
    int idx = -1;
    int i;
    for (i = 0; i < n; i++) if (set[i] == ch) { idx = i; break; }
    if (idx < 0) {
        char up = (ch >= 'a' && ch <= 'z') ? (char)(ch - 'a' + 'A') : ch;
        for (i = 0; i < n; i++) if (set[i] == up) { idx = i; break; }
        if (idx < 0) return set[0];
        if (d < 0) return set[idx];
        idx = (idx + 1) % n;
        return set[idx];
    }
    idx = (idx + d) % n;
    if (idx < 0) idx += n;
    return set[idx];
}

/* Open the rename dialog on the pattern on screen, seeded with its name. */
static void modal_open_rename(composer_t *c) {
    if (c->pat < 0 || (size_t)c->pat >= c->song->pattern_count) {
        toast(c, "NO PATTERN");
        return;
    }
    const char *name = c->song->patterns[c->pat].name;
    size_t n = strlen(name);
    if (n > COMPOSER_RENAME_MAX) n = COMPOSER_RENAME_MAX;
    memcpy(c->modal_name, name, n);
    c->modal_name[n] = '\0';
    c->modal_caret = (uint8_t)(n ? n - 1 : 0);
    c->rename_section = 0;
    c->rename_inst = 0;
    modal_open(c, COMPOSER_MODAL_RENAME);
}

/* Rename the section under the cursor: EDIT + the section (CURSOR) knob. */
static void modal_open_section_rename(composer_t *c) {
    const bax_form_t *f;
    const char *name;
    size_t n;
    if (!song_is_structured(c)) { toast(c, "ONLY A STRUCTURED SONG"); return; }
    if (c->form_cursor < 0 || c->sec_cursor < 0) { toast(c, "NO SECTION"); return; }
    f = &c->song->forms[c->form_cursor];
    if ((size_t)c->sec_cursor >= f->section_count) { toast(c, "SELECT: ADD SECTION"); return; }
    name = f->section_names[c->sec_cursor];
    n = strlen(name);
    if (n > COMPOSER_RENAME_MAX) n = COMPOSER_RENAME_MAX;
    memcpy(c->modal_name, name, n);
    c->modal_name[n] = '\0';
    c->modal_caret = (uint8_t)(n ? n - 1 : 0);
    c->rename_section = 1;
    c->rename_inst = 0;
    modal_open(c, COMPOSER_MODAL_RENAME);
}

/* Rename the instrument on screen: EDIT + K3 on the Instrument page. */
static void modal_open_inst_rename(composer_t *c) {
    const char *name;
    size_t n;
    if (c->inst < 0 || (size_t)c->inst >= c->song->instrument_count) {
        toast(c, "NO INSTRUMENT");
        return;
    }
    name = c->song->instruments[c->inst].name;
    n = strlen(name);
    if (n > COMPOSER_RENAME_MAX) n = COMPOSER_RENAME_MAX;
    memcpy(c->modal_name, name, n);
    c->modal_name[n] = '\0';
    c->modal_caret = (uint8_t)(n ? n - 1 : 0);
    c->rename_section = 0;
    c->rename_inst = 1;
    modal_open(c, COMPOSER_MODAL_RENAME);
}

static void modal_commit_rename(composer_t *c) {
    edit_status_t st;
    if (c->rename_inst) {
        st = edit_inst_rename(c->song, (size_t)c->inst, c->modal_name);
        if (st != EDIT_OK) {
            toast_status(c, st); /* keep the dialog open so the name can be fixed */
            return;
        }
        modal_close(c);
        done(c, EDIT_OK);
        toast(c, "INSTRUMENT RENAMED");
        return;
    }
    if (c->rename_section) {
        int sec = cur_section_index(c);
        st = (sec < 0) ? EDIT_RANGE : edit_section_rename(c->song, (size_t)sec, c->modal_name);
        if (st != EDIT_OK) { toast_status(c, st); return; }
        modal_close(c);
        done(c, EDIT_OK);
        toast(c, "SECTION RENAMED");
        return;
    }
    st = edit_pattern_rename(c->song, (size_t)c->pat, c->modal_name);
    if (st != EDIT_OK) {
        toast_status(c, st); /* keep the dialog open so the name can be fixed */
        return;
    }
    modal_close(c);
    done(c, EDIT_OK);
    toast(c, "PATTERN RENAMED");
}

/* ---------------------------------------------------------------- */
/* Wave preset picker (feature 016)                                  */
/* ---------------------------------------------------------------- */

static void modal_open_pick_wave(composer_t *c) {
    int p;
    if (composer_voice(c) != BAX_VOICE_WAVE) {
        toast(c, "NOT A WAVE INSTRUMENT");
        return;
    }
    p = edit_wave_preset_match(c->song, (size_t)c->inst);
    c->modal_caret = (uint8_t)(p >= 0 ? p : 0);
    modal_open(c, COMPOSER_MODAL_PICK_WAVE);
}

static void modal_choose_wave(composer_t *c) {
    int pick = (int)c->modal_caret;
    int cur = edit_wave_preset_match(c->song, (size_t)c->inst);
    if (pick < 0 || pick >= EDIT_WAVE_PRESETS) return;
    c->modal = COMPOSER_MODAL_NONE;
    if (pick == cur) { /* already this wave: nothing to lose, nothing to ask */
        c->redraw |= CW_ALL;
        return;
    }
    c->modal_pick = (uint8_t)pick;
    modal_open(c, COMPOSER_MODAL_CONFIRM_WAVE);
}

static void modal_commit_wave(composer_t *c) {
    edit_status_t st;
    c->modal = COMPOSER_MODAL_NONE;
    c->redraw |= CW_ALL;
    st = edit_inst_wave_preset(c->song, (size_t)c->inst, c->modal_pick);
    if (st != EDIT_OK) { toast_status(c, st); return; }
    clamp_state(c);
    done(c, EDIT_OK);
    toast(c, "WAVE REPLACED");
}

/* ---------------------------------------------------------------- */
/* New instrument (feature 016)                                      */
/* ---------------------------------------------------------------- */

static void modal_new_instrument(composer_t *c) {
    static const bax_voice_type_t types[4] = {
        BAX_VOICE_PULSE1, BAX_VOICE_PULSE2, BAX_VOICE_WAVE, BAX_VOICE_NOISE
    };
    size_t idx = 0;
    edit_status_t st;
    int pick = (int)c->modal_caret < 4 ? (int)c->modal_caret : 0;
    c->modal = COMPOSER_MODAL_NONE;
    c->redraw |= CW_ALL;
    st = edit_inst_new_type(c->song, types[pick], &idx);
    if (st != EDIT_OK) { toast_status(c, st); return; }
    c->inst = (int16_t)idx;
    c->env_sweep = 0;
    clamp_state(c);
    done(c, EDIT_OK);
    toast(c, "NEW INSTRUMENT");
}

/* Delete the selected instrument, but only when nothing references it. */
static void modal_open_delete_inst(composer_t *c) {
    if (c->inst < 0 || (size_t)c->inst >= c->song->instrument_count) {
        toast(c, "NO INSTRUMENT");
        return;
    }
    if (edit_inst_in_use(c->song, (size_t)c->inst) > 0) {
        toast(c, "INSTRUMENT IS IN USE");
        return;
    }
    modal_open(c, COMPOSER_MODAL_DELETE_INSTRUMENT);
}

static void modal_delete_inst(composer_t *c) {
    int idx = c->inst;
    edit_status_t st;
    c->modal = COMPOSER_MODAL_NONE;
    c->redraw |= CW_ALL;
    st = edit_inst_delete(c->song, (size_t)idx);
    if (st != EDIT_OK) { toast_status(c, st); return; }
    if (c->song->instrument_count == 0) c->inst = -1;
    else if (idx >= (int)c->song->instrument_count) c->inst = (int16_t)(c->song->instrument_count - 1);
    c->env_sweep = 0;
    clamp_state(c);
    done(c, EDIT_OK);
    toast(c, "INSTRUMENT DELETED");
}

/* Buttons inside a dialog: SELECT confirms, HOME cancels, everything else is
 * ignored so a stray press cannot lose the dialog. */
static void modal_button(composer_t *c, ctl_button_t b, int pressed) {
    if (b == BTN_EDIT) {
        c->edit_down = pressed ? 1 : 0;
        c->redraw |= CW_STATUS;
        return;
    }
    if (!pressed) {
        if (b == BTN_HOME) { /* swallow the release of the cancelling press */ }
        return;
    }
    if (b == BTN_HOME) { modal_close(c); toast(c, "CANCELLED"); return; }
    if (b != BTN_SELECT) return;
    if (c->modal == COMPOSER_MODAL_NEW_PATTERN) modal_new_pattern(c);
    else if (c->modal == COMPOSER_MODAL_NEW_SECTION) modal_new_section(c);
    else if (c->modal == COMPOSER_MODAL_PICK_PATTERN) modal_commit_pick_pattern(c);
    else if (c->modal == COMPOSER_MODAL_RENAME) modal_commit_rename(c);
    else if (c->modal == COMPOSER_MODAL_PICK_WAVE) modal_choose_wave(c);
    else if (c->modal == COMPOSER_MODAL_CONFIRM_WAVE) modal_commit_wave(c);
    else if (c->modal == COMPOSER_MODAL_NEW_INSTRUMENT) modal_new_instrument(c);
    else if (c->modal == COMPOSER_MODAL_DELETE_INSTRUMENT) modal_delete_inst(c);
}

/* Encoders inside a dialog. */
static void modal_encoder(composer_t *c, ctl_encoder_t e, int d) {
    if (c->modal == COMPOSER_MODAL_PICK_PATTERN) {
        int n = (int)c->song->pattern_count; /* NEW is the entry after the last */
        if (e == ENC_CURSOR || e == ENC_PAGE || e == ENC_K1 || e == ENC_K2) {
            int next = clampi((int)c->modal_caret + d, 0, n);
            if (next != (int)c->modal_caret) {
                c->modal_caret = (uint8_t)next;
                c->redraw |= CW_ALL;
            }
        }
        return;
    }
    if (c->modal == COMPOSER_MODAL_PICK_WAVE) {
        if (e == ENC_CURSOR || e == ENC_PAGE || e == ENC_K1 || e == ENC_K2) {
            int next = clampi((int)c->modal_caret + d, 0, EDIT_WAVE_PRESETS - 1);
            if (next != (int)c->modal_caret) {
                c->modal_caret = (uint8_t)next;
                c->redraw |= CW_ALL;
            }
        }
        return;
    }
    if (c->modal == COMPOSER_MODAL_NEW_INSTRUMENT) {
        if (e == ENC_CURSOR || e == ENC_PAGE || e == ENC_K1 || e == ENC_K2) {
            int next = clampi((int)c->modal_caret + d, 0, 3);
            if (next != (int)c->modal_caret) {
                c->modal_caret = (uint8_t)next;
                c->redraw |= CW_ALL;
            }
        }
        return;
    }
    if (c->modal == COMPOSER_MODAL_RENAME) {
        size_t len = strlen(c->modal_name);
        if (e == ENC_CURSOR || e == ENC_K2) {
            int next = clampi((int)c->modal_caret + d, 0, len ? (int)len - 1 : 0);
            c->modal_caret = (uint8_t)next;
            c->redraw |= CW_BODY;
        } else if (e == ENC_K1 || e == ENC_K3) {
            if (len == 0 || c->modal_caret >= len) return;
            c->modal_name[c->modal_caret] = rename_cycle(c->modal_name[c->modal_caret], e == ENC_K1 ? -1 : 1);
            c->redraw |= CW_BODY;
        }
        return;
    }
    (void)e;
    (void)d;
    /* NEW_PATTERN: nothing to adjust; the dialog waits for SELECT or HOME. */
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
    int n = (int)c->song->pattern_count;
    int cur = c->pat < 0 ? 0 : (int)c->pat;
    /* Turning past the last pattern asks before it creates one: scrolling through
       the patterns must never accumulate stray empty patterns. */
    if (d > 0 && (n == 0 || cur >= n - 1)) {
        modal_open(c, COMPOSER_MODAL_NEW_PATTERN);
        return;
    }
    c->pat = (int16_t)clampi(cur + d, 0, n - 1);
    c->step = 0;
    clamp_state(c);
    body(c);
}

/* How many samples this instrument's wave has: the model allows 16 or 32
 * (feature 015 draws exactly that many, so nothing is hidden in a window). */
static int wave_sample_count(const composer_t *c) {
    int i = c->inst;
    if (i >= 0 && (size_t)i < c->song->instrument_count) {
        size_t n = c->song->instruments[i].wave.count;
        if (n > 0 && n <= BAX_MAX_WAVE_SAMPLES) return (int)n;
    }
    return BAX_MAX_WAVE_SAMPLES;
}

/* Wave sample cursor: one sample per click. */
static void wave_cursor_move(composer_t *c, int d) {
    int last = wave_sample_count(c) - 1;
    c->wave_cursor = (uint8_t)clampi((int)c->wave_cursor + d, 0, last);
    c->wave_scroll = 0; /* every sample is on screen now */
    body(c);
}

/* PAGE walks the samples by 16 (a fast walk, not a window scroll: the graph
 * draws the whole wave, feature 015 FR-012). */
static void wave_page_walk(composer_t *c, int d) {
    int last = wave_sample_count(c) - 1;
    c->wave_cursor = (uint8_t)clampi((int)c->wave_cursor + d * WAVE_SAMPLES_PER_PAGE, 0, last);
    c->wave_scroll = 0;
    body(c);
}

static void instrument_select_knob(composer_t *c, int d) {
    if (c->song->instrument_count == 0) {
        toast(c, "NO INSTRUMENT");
        return;
    }
    c->inst = (int16_t)clampi((c->inst < 0 ? 0 : c->inst) + d, 0, (int)c->song->instrument_count - 1);
    c->env_sweep = 0;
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

/* CURSOR on a structured Song: walk the form's sections and the trailing "+"
 * stop (feature 013). Turning never edits: the "+" stop is where SELECT adds a
 * section, so overscroll cannot create one by accident. */
static void song_section_move(composer_t *c, int d) {
    int n = (int)c->song->forms[c->form_cursor].section_count;
    if (n == 0) { toast(c, "NO SECTIONS"); return; }
    int cur = c->sec_cursor < 0 ? 0 : (int)c->sec_cursor;
    int next = clampi(cur + d, 0, n); /* n = the "+" stop */
    if (next == c->sec_cursor) return;
    c->sec_cursor = (int16_t)next;
    c->sec_pat = -1;
    body(c);
}

/* PAGE on a structured Song: pick the role lane (feature 013: moved from K2). */
static void song_role_move(composer_t *c, int d) {
    c->role_cursor = (uint8_t)clampi((int)c->role_cursor + d, 0, EDIT_ROLE_COUNT - 1);
    c->sec_pat = -1;
    body(c);
}

static void song_knob(composer_t *c, int k, int d) {
    bax_song_t *s = c->song;
    if (!song_is_structured(c)) {
        /* Classic song: tempo, steps, channel, instrument (same as before). */
        switch (k) {
            case 0: done(c, edit_adjust_bpm(c->song, d * step_mult(c))); break;
            case 1: done(c, edit_adjust_steps_per_bar(c->song, d)); break;
            case 2: select_channel(c, c->channel + d); break;
            default: {
                if (s->instrument_count == 0) { toast(c, "NO INSTRUMENT"); break; }
                int cur = edit_channel_inst_index(s, c->channel);
                int next = clampi((cur < 0 ? 0 : cur) + d, 0, (int)s->instrument_count - 1);
                edit_status_t st = edit_channel_set_inst(c->song, c->channel, (size_t)next);
                if (st == EDIT_OK) c->inst = (int16_t)next;
                done(c, st);
                break;
            }
        }
        return;
    }
    /* Structured song: the grid is moved by CURSOR (section) and PAGE (role), so
       K1-K4 edit values (feature 013). */
    if (k == 0) {
        /* K1: PATTERN. A plain turn only moves the pattern cursor over the
           existing tiles and the trailing "+" slot (the append position, as on
           the Pattern screen); EDIT+K1 changes the selected tile's pattern, or
           appends one when the "+" slot is selected. Navigation never edits and
           editing never navigates, so every tile of a multi-tile role stays
           reachable, and turning back and forth on a one-tile role cycles its
           pattern instead of appending tiles. */
        if (c->sec_cursor < 0) { toast(c, "NO SECTION"); return; }
        const bax_form_t *f = &s->forms[c->form_cursor];
        if ((size_t)c->sec_cursor >= f->section_count) { toast(c, "SELECT: ADD SECTION"); return; }
        const char *sn = f->section_names[c->sec_cursor];
        const bax_section_t *sec = bax_song_find_section(s, sn);
        if (!sec) { toast(c, "SECTION NOT FOUND"); return; }
        size_t sec_idx = (size_t)(sec - s->sections);
        int pc = edit_section_role_pattern_count(s, sec_idx, c->role_cursor);
        if (c->edit_down) {
            if (c->sec_pat < 0 || c->sec_pat > pc) {
                /* Nothing selected yet: pick the first tile without editing. */
                c->sec_pat = (int16_t)(pc > 0 ? 0 : pc);
                body(c);
                return;
            }
            if (c->sec_pat == pc) {
                /* The "+" slot: append a tile for the current pattern. */
                if (s->pattern_count == 0) { toast(c, "NO PATTERNS"); return; }
                size_t pat = c->pat >= 0 ? (size_t)c->pat : 0;
                edit_status_t st = edit_section_insert_pattern(c->song, sec_idx, c->role_cursor, (size_t)pc, pat);
                if (st != EDIT_OK) { toast_status(c, st); return; }
                c->sec_pat = (int16_t)pc; /* the tile just appended */
                done(c, EDIT_OK);
                return;
            }
            {
                /* Cycle the selected tile's pattern. */
                const bax_section_part_t *part = cur_role_part(c, c->role_cursor);
                const char *cur = (part && c->sec_pat < (int)part->pattern_count)
                                  ? part->patterns[c->sec_pat] : "";
                const bax_pattern_t *cp = cur[0] ? bax_song_find_pattern(c->song, cur) : NULL;
                int cur_idx = cp ? (int)(cp - c->song->patterns) : 0;
                int new_idx = clampi(cur_idx + d, 0, (int)c->song->pattern_count - 1);
                if (new_idx != cur_idx)
                    done(c, edit_section_set_pattern(c->song, sec_idx, c->role_cursor,
                                                     (size_t)c->sec_pat, (size_t)new_idx));
                body(c);
            }
            return;
        }
        {
            int next;
            if (c->sec_pat < 0) next = d > 0 ? 0 : (pc > 0 ? pc - 1 : 0);
            else next = c->sec_pat + d;
            c->sec_pat = (int16_t)clampi(next, 0, pc);
            body(c);
        }
    } else if (k == 1) {
        /* K2: INSTRUMENT for the selected role's channel (auto-form inst list). */
        if (s->instrument_count == 0) { toast(c, "NO INSTRUMENT"); return; }
        if (!s->channel_auto_form) { toast(c, "K2: UNUSED HERE"); return; }
        int cur = edit_auto_form_inst_index(s, c->role_cursor);
        int next = clampi((cur < 0 ? 0 : cur) + d, 0, (int)s->instrument_count - 1);
        if (next == cur) return;
        done(c, edit_auto_form_set_inst(c->song, c->role_cursor, s->instruments[next].name));
    } else if (k == 2) {
        /* K3: TEMPO. */
        done(c, edit_adjust_bpm(c->song, d * step_mult(c)));
    } else {
        /* K4: FORM — the builder works on one form at a time, so this switches
           which form the Song screen is showing (feature 015; Steps/bar stays on
           the GLO settings page where it belongs). */
        int n = (int)s->form_count;
        if (n <= 1) return;
        int next = clampi(c->form_cursor + d, 0, n - 1);
        if (next == c->form_cursor) return;
        c->form_cursor = (int16_t)next;
        c->sec_cursor = s->forms[c->form_cursor].section_count > 0 ? 0 : -1;
        c->sec_pat = -1;
        body(c);
    }
}

/* EDIT + K4: the instrument the note at the cursor sounds with (an `inst <name>`
 * switch in front of it). Cycles the song's instruments, then "(default)". */
static void pattern_inst_knob(composer_t *c, int d) {
    const bax_song_t *s = c->song;
    if (!need_pattern(c)) return;
    step_cell_t cell;
    int has;
    cursor_cell(c, &cell, &has);
    if (!has) { toast(c, "STEP IS NOT A NOTE"); return; }
    if (cell.kind == STEP_CONT) { toast_status(c, EDIT_INSIDE_NOTE); return; }
    if (s->instrument_count == 0) { toast(c, "NO INSTRUMENT IN SONG"); return; }
    const char *cur_name = edit_pattern_inst_at(&s->patterns[c->pat], c->step);
    int cur = instrument_index_by_name(s, cur_name);
    int n = (int)s->instrument_count;
    int next = clampi(cur + d, -1, n - 1); /* -1 = the channel default */
    if (next == cur) return;
    done(c, edit_pattern_set_inst(c->song, (size_t)c->pat, c->step,
                                  next < 0 ? "" : s->instruments[next].name));
}

static void pattern_knob(composer_t *c, int k, int d) {
    if (c->edit_down && k == 2) { modal_open_rename(c); return; }   /* EDIT + K3 */
    if (c->edit_down && k == 3) { pattern_inst_knob(c, d); return; } /* EDIT + K4 */
    switch (k) {
        case 0: pattern_note_knob(c, d); break;
        case 1: pattern_length_knob(c, d); break;
        case 2: pattern_select_knob(c, d); break;
        default: pattern_effect_knob(c, d); break;
    }
}

static void sequence_knob(composer_t *c, int k, int d) {
    const bax_song_t *s = c->song;
    if (song_is_structured(c)) {
        int sec = cur_section_index(c);
        const bax_section_part_t *part = (sec >= 0) ? cur_role_part(c, c->channel) : NULL;
        int n = part ? (int)part->pattern_count : 0;
        if (k == 2) { toast(c, "K3: UNUSED HERE"); return; }
        if (!part || n == 0) { toast(c, "EMPTY: PRESS SELECT"); return; }
        if (c->tile >= (uint16_t)n) { toast(c, "NO TILE"); return; }
        if (k == 0) {
            const bax_pattern_t *p = bax_song_find_pattern(s, part->patterns[c->tile]);
            int cur = p ? (int)(p - s->patterns) : 0;
            int next = clampi(cur + d, 0, (int)s->pattern_count - 1);
            done(c, edit_section_set_pattern(c->song, (size_t)sec, c->channel, c->tile, (size_t)next));
        } else {
            toast(c, "K2: UNUSED HERE");
        }
        return;
    }
    {
        size_t seq = 0;
        edit_status_t st = edit_channel_chain(s, c->channel, &seq);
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
        {
            const bax_sequence_t *sq = &s->sequences[seq];
            const bax_seq_item_t *it;
            if (sq->item_count == 0) {
                toast(c, "EMPTY: PRESS SELECT");
                return;
            }
            it = &sq->items[c->tile];
            if (k == 0) {
                if (s->pattern_count == 0) {
                    toast(c, "NO PATTERN");
                    return;
                }
                {
                    const bax_pattern_t *p = bax_song_find_pattern(s, it->pattern_name);
                    int cur = p ? (int)(p - s->patterns) : 0;
                    int next = clampi(cur + d, 0, (int)s->pattern_count - 1);
                    done(c, edit_seq_set_pattern(c->song, seq, c->tile, (size_t)next));
                }
            } else {
                int oct = clampi(it->oct_offset + d, EDIT_OCT_OFFSET_MIN, EDIT_OCT_OFFSET_MAX);
                done(c, edit_seq_set_oct(c->song, seq, c->tile, oct));
            }
        }
    }
}

/* Instrument page map, the same for every voice (feature 015 follow-up):
 *   CURSOR = instrument list, PAGE = 8 instruments — the movement encoders.
 *   K1 = timbre: DUTY (pulse) / WIDTH (noise) / WAVE VOL (wave)
 *   K2 = level:  VOLUME (pulse/noise) / PRESET picker (wave)
 *   K3 = LENGTH
 *   K4 = SWEEP dialog (Pulse 1 only) / unused (the control-table gate reports it).
 * The wave sample editor lives on ENV only, so selecting a wave instrument can
 * never silently turn CURSOR/PAGE into sample movement. */
static void instrument_knob(composer_t *c, int k, int d) {
    int voice = composer_voice(c);
    if (c->edit_down && k == 2) { modal_open_inst_rename(c); return; } /* EDIT + K3 */
    if (c->edit_down && k == 3) { modal_open_delete_inst(c); return; } /* EDIT + K4 */
    if (voice == BAX_VOICE_WAVE) {
        switch (k) {
            case 0: inst_adjust(c, IP_WAVE_SAMPLE, c->wave_cursor, d * step_mult(c)); break;
            case 1: inst_adjust(c, IP_WAVE_VOL, 0, d); break;
            case 2: modal_open_pick_wave(c); break;
            default: toast(c, "K4: UNUSED HERE"); break;
        }
        return;
    }
    switch (k) {
        case 0: inst_adjust(c, primary_param(voice), 0, d); break;
        case 1: inst_adjust(c, IP_ENV_LEVEL, 0, d); break;
        case 2: inst_adjust(c, IP_ENV_PERIOD, 0, d); break;
        default:
            if (voice == BAX_VOICE_NOISE) inst_adjust(c, IP_LENGTH, 0, d * step_mult(c));
            else toast(c, "K4: UNUSED HERE");
            break;
    }
}

/* Sweep mode cycle for the ENV sweep view (OFF -> UP -> DOWN). */
static void sweep_mode_step(composer_t *c, int d) {
    int on = edit_inst_get(c->song, (size_t)c->inst, IP_SWEEP_PRESENT, 0) > 0;
    int dir = edit_inst_get(c->song, (size_t)c->inst, IP_SWEEP_DIR, 0);
    int mode = !on ? 0 : (dir == BAX_SWEEP_DIR_UP ? 1 : 2);
    int next = clampi(mode + d, 0, 2);
    if (next == mode) return;
    if (next == 0) {
        inst_adjust(c, IP_SWEEP_PRESENT, 0, -1);
    } else {
        if (!on) inst_adjust(c, IP_SWEEP_PRESENT, 0, 1);
        {
            int want = next == 1 ? BAX_SWEEP_DIR_UP : BAX_SWEEP_DIR_DOWN;
            if (dir != want) inst_adjust(c, IP_SWEEP_DIR, 0, want - dir);
        }
    }
}

static void env_knob(composer_t *c, int k, int d) {
    if (k == 3) {
        /* K4 had no per-envelope meaning. */
        toast(c, "K4: UNUSED HERE");
        return;
    }
    int voice = composer_voice(c);
    if (voice == BAX_VOICE_PULSE1 && c->env_sweep) {
        if (k == 0) inst_adjust(c, IP_SWEEP_TIME, 0, d);
        else if (k == 1) sweep_mode_step(c, d);
        else inst_adjust(c, IP_SWEEP_SHIFT, 0, d);
        return;
    }
    if (voice == BAX_VOICE_WAVE) {
        if (k == 0) {
            inst_adjust(c, IP_WAVE_SAMPLE, c->wave_cursor, d * step_mult(c));
        } else if (k == 1) {
            inst_adjust(c, IP_WAVE_VOL, 0, d);
        } else {
            modal_open_pick_wave(c);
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

static void scale_global_knob(composer_t *c, int k, int d) {
    int which = (k + 2) & 3; /* GLOBAL: tempo, steps per bar, root, mode */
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
            /* A wave's level IS its wave volume, so IP_VOL did nothing there
               (feature 016: "level cannot be changed"). */
            if (c->song->instruments[i].type == BAX_VOICE_WAVE)
                done(c, edit_inst_adjust(c->song, (size_t)i, IP_WAVE_VOL, 0, d));
            else
                /* Pulse/noise use the hardware envelope's initial level; a plain
                 * vol= is never rendered on those voices (feature 016 follow-up).
                 * Wave channel level IS its wave volume (handled above). */
                done(c, edit_inst_adjust(c->song, (size_t)i, IP_ENV_LEVEL, 0, d));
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
        case PG_SEQUENCE: sequence_knob(c, k, d); break;
        case PG_INSTRUMENT: instrument_knob(c, k, d); break;
        case PG_MIX: mix_knob(c, k, d); break;
        case PG_ENV: env_knob(c, k, d); break;
        case PG_LFO: lfo_knob(c, k, d); break;
        case PG_FX: fx_knob(c, k, d); break;
        case PG_ARP: arp_knob(c, k, d); break;
        case PG_GLOBAL: scale_global_knob(c, k, d); break;
        default: break;
    }
}

/* ------------------------------------------------------------------------ */
/* Cursor / page encoders                                                    */
/* ------------------------------------------------------------------------ */

static void sequence_cursor(composer_t *c, int d) {
    size_t seq;
    edit_status_t st;
    int n;
    if (song_is_structured(c)) {
        int sec = cur_section_index(c);
        const bax_section_part_t *part = (sec >= 0) ? cur_role_part(c, c->channel) : NULL;
        n = part ? (int)part->pattern_count : 0;
        if (n == 0) {
            toast(c, "EMPTY: PRESS SELECT");
            return;
        }
        if (c->edit_down) {
            /* EDIT + cursor moves the pattern tile within the role part. */
            int to = clampi((int)c->tile + d, 0, n - 1);
            if (to != (int)c->tile) {
                const bax_pattern_t *pp = bax_song_find_pattern(c->song, part->patterns[c->tile]);
                int pi = pp ? (int)(pp - c->song->patterns) : -1;
                if (pi >= 0) {
                    edit_status_t mv = edit_section_remove_pattern(c->song, (size_t)sec, c->channel, c->tile);
                    if (mv == EDIT_OK)
                        mv = edit_section_insert_pattern(c->song, (size_t)sec, c->channel, (size_t)to, (size_t)pi);
                    if (mv == EDIT_OK) c->tile = (uint16_t)to;
                    done(c, mv);
                }
            }
            return;
        }
        c->tile = (uint16_t)clampi((int)c->tile + d, 0, n - 1);
        body(c);
        return;
    }
    st = edit_channel_chain(c->song, c->channel, &seq);
    if (st != EDIT_OK) {
        toast_status(c, st);
        return;
    }
    n = (int)c->song->sequences[seq].item_count;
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
            if (song_is_structured(c)) {
                if (c->edit_down) modal_open_section_rename(c); /* EDIT + cursor */
                else song_section_move(c, d);
            } else {
                select_channel(c, c->channel + d);
            }
            break;
        case PG_MIX:
            select_channel(c, c->channel + d);
            break;
        case PG_PATTERN:
        case PG_FX:
            move_step(c, d);
            break;
        case PG_SEQUENCE:
            sequence_cursor(c, d);
            break;
        case PG_INSTRUMENT:
            /* EDIT+CURSOR moves the wave sample cursor; bare CURSOR keeps the
               instrument list. Turning past the last instrument asks to add a
               new one (the same rule as a new pattern). */
            if (composer_voice(c) == BAX_VOICE_WAVE && c->edit_down) {
                wave_cursor_move(c, d);
            } else if (d > 0 && !c->edit_down &&
                       (c->song->instrument_count == 0 ||
                        c->inst >= (int)c->song->instrument_count - 1)) {
                modal_open_new_instrument(c);
            } else {
                instrument_select_knob(c, d);
            }
            break;
        case PG_ENV:
            if (composer_voice(c) == BAX_VOICE_WAVE) wave_cursor_move(c, d);
            else toast(c, "CURSOR: WAVE INSTRUMENT ONLY");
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
        case PG_SONG:
            if (song_is_structured(c)) song_role_move(c, d);
            break;
        case PG_PATTERN:
        case PG_FX:
            move_step(c, d * STEPS_PER_PAGE);
            break;
        case PG_INSTRUMENT:
            /* PAGE pages the instrument list by 8 for every voice. The wave
               sample walk belongs to the ENV editor (feature 015 follow-up). */
            instrument_select_knob(c, d * INSTR_PER_PAGE);
            break;
        case PG_ENV:
            if (composer_voice(c) == BAX_VOICE_WAVE) wave_page_walk(c, d);
            else toast(c, "PAGE: WAVE INSTRUMENT ONLY");
            break;
        case PG_SEQUENCE:
            /* PAGE moves down the channel lanes; CURSOR scrolls the selected
               lane's row of tiles (feature 015: PAGE used to page the same axis
               as CURSOR, which is what the panel's ALGORITHM knob should not do). */
            select_channel(c, c->channel + d);
            break;
        default:
            break;
    }
}

void composer_encoder(composer_t *c, ctl_encoder_t e, int delta) {
    if (delta == 0 || (unsigned)e >= (unsigned)ENC_COUNT) return;
    if (c->modal) { modal_encoder(c, e, delta); return; }
    if (c->nav.help) return;
    page_t page = composer_page(c);
    ctl_control_t ctl = { CTL_ENCODER, (uint8_t)e };
    ctl_ctx_t ctx;
    composer_ctl_ctx(c, &ctx);
    /* K4 has no normal job on a pulse/wave Instrument page, but EDIT+K4 is
       DELETE. Bypass the unused gate so the combo reaches the page handler. */
    if (page == PG_INSTRUMENT && c->edit_down && e == ENC_K4) {
        modal_open_delete_inst(c);
        return;
    }
    if (ctl_job(page, ctl, &ctx).unused) {
        char buf[COMPOSER_TOAST_LEN];
        ctl_unused_text(page, ctl, &ctx, buf, sizeof(buf));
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
    if (page == PG_ENV) c->env_sweep = 0;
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
            if (song_is_structured(c)) {
                /* On the trailing "+" stop, SELECT adds a section (feature 013:
                   the slot is drawn on the strip, so confirm it like any other
                   selected item). Anywhere else it opens the selected tile's
                   pattern in the Pattern screen. */
                if (c->sec_cursor < 0 ||
                    (size_t)c->sec_cursor >= c->song->forms[c->form_cursor].section_count) {
                    /* Ask first, like the NEW PATTERN card (feature 016): one
                       press never creates a section on its own. */
                    modal_open(c, COMPOSER_MODAL_NEW_SECTION);
                    break;
                }
                {
                    const bax_section_t *sec = bax_song_find_section(c->song,
                        c->song->forms[c->form_cursor].section_names[c->sec_cursor]);
                    if (sec && c->sec_pat >= 0) {
                        const bax_section_part_t *part = cur_role_part(c, c->role_cursor);
                        const char *pn = (part && c->sec_pat < (int)part->pattern_count)
                                         ? part->patterns[c->sec_pat] : "";
                        const bax_pattern_t *p = pn[0] ? bax_song_find_pattern(c->song, pn) : NULL;
                        if (p) c->pat = (int16_t)(p - c->song->patterns);
                    }
                }
                c->step = 0;
                nav_goto(&c->nav, SCREEN_PATTERN);
                c->redraw |= CW_ALL;
            } else {
                /* Classic song: offer to make sectional. */
                edit_status_t st = edit_song_make_sectional(c->song);
                if (st == EDIT_OK) {
                    c->form_cursor = 0;
                    c->sec_cursor = 0;
                    c->sec_pat = -1;
                    c->events |= CEV_MODEL_CHANGED;
                    toast(c, "STRUCTURED: SECTIONS = CURSOR KNOB");
                    body(c);
                } else {
                    toast_status(c, st);
                }
            }
            break;
        }
        case PG_PATTERN:
            if (need_pattern(c)) {
                done(c, c->edit_down ? edit_pattern_set_hold(c->song, c->pat, c->step)
                                     : edit_pattern_set_rest(c->song, c->pat, c->step));
            }
            break;
        case PG_SEQUENCE: {
            size_t seq;
            edit_status_t st;
            if (song_is_structured(c)) {
                int sec = cur_section_index(c);
                const bax_section_part_t *part = (sec >= 0) ? cur_role_part(c, c->channel) : NULL;
                int n = part ? (int)part->pattern_count : 0;
                if (sec < 0) { toast(c, "NO SECTION"); break; }
                if (c->edit_down) {
                    if (n == 0) { toast(c, "EMPTY: NOTHING TO REMOVE"); break; }
                    done(c, edit_section_remove_pattern(c->song, (size_t)sec, c->channel, c->tile));
                    clamp_state(c);
                    break;
                }
                modal_open_pick_pattern(c); /* ask which pattern (feature 016) */
                break;
            }
            st = edit_channel_chain(c->song, c->channel, &seq);
            if (st != EDIT_OK) {
                toast_status(c, st);
                break;
            }
            {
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
                modal_open_pick_pattern(c); /* ask which pattern (feature 016) */
            }
            break;
        }
        case PG_INSTRUMENT:
            if (c->edit_down) {
                modal_open_new_instrument(c);
            } else if (need_instrument(c)) {
                done(c, edit_channel_set_inst(c->song, c->channel, (size_t)c->inst));
            }
            break;
        case PG_MIX:
            if (c->edit_down) mix_toggle_solo(&c->mix, c->channel);
            else mix_toggle_mute(&c->mix, c->channel);
            c->events |= CEV_MIX_CHANGED;
            body(c);
            break;
        case PG_ENV:
            if (composer_voice(c) == BAX_VOICE_WAVE) {
                modal_open_pick_wave(c);
            } else if (composer_voice(c) == BAX_VOICE_PULSE1) {
                c->env_sweep = (uint8_t)!c->env_sweep;
                c->redraw |= CW_ALL;
                toast(c, c->env_sweep ? "SWEEP" : "ENVELOPE");
            } else {
                /* Pulse 2/noise have no list here: SELECT is DONE. */
                nav_goto(&c->nav, SCREEN_INSTRUMENT);
                c->redraw |= CW_ALL;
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
    if (c->modal) { modal_button(c, b, pressed); return; }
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
    ctl_ctx_t ctx;
    composer_ctl_ctx(c, &ctx);
    if (ctl_job(page, ctl, &ctx).unused) {
        char buf[COMPOSER_TOAST_LEN];
        ctl_unused_text(page, ctl, &ctx, buf, sizeof(buf));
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
            /* On the Pattern screen PLAY auditions just that pattern. */
            if (composer_page(c) == PG_PATTERN) {
                c->solo = c->solo ? 0 : 1;
                toast(c, c->solo ? "PLAY: THIS PATTERN" : "PLAY: WHOLE SONG");
                c->redraw |= CW_STATUS;
            }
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

/* The instrument a struck key should sound. Priority: the note's own `inst`
 * switch at the cursor, then the hit under the cursor, then the page's selected
 * instrument or the channel default, then any instrument in the song — a key
 * press must never be silent just because the channel has no default. */
static int audition_inst_index(const composer_t *c) {
    const bax_song_t *s = c->song;
    page_t page = composer_page(c);
    if (s->instrument_count == 0) return -1;
    if (page == PG_INSTRUMENT || page == PG_ENV || page == PG_LFO || page == PG_ARP) {
        if (c->inst >= 0 && (size_t)c->inst < s->instrument_count) return c->inst;
    }
    if (page == PG_PATTERN && c->pat >= 0) {
        const bax_pattern_t *p = &s->patterns[c->pat];
        step_cell_t cell;
        int has;
        cursor_cell(c, &cell, &has);
        if (has && cell.kind == STEP_HIT) {
            int hit = instrument_index_by_name(s, p->tokens[cell.tok].text);
            if (hit >= 0) return hit;
        }
        int own = instrument_index_by_name(s, edit_pattern_inst_at(p, c->step));
        if (own >= 0) return own;
    }
    int chan = edit_channel_inst_index(s, c->channel);
    if (chan >= 0) return chan;
    if (c->inst >= 0 && (size_t)c->inst < s->instrument_count) return c->inst;
    return 0;
}

void composer_note_key(composer_t *c, int key_index, int pressed) {
    if (key_index < 0 || key_index >= CTL_NOTE_KEYS) return;
    if (!pressed) {
        c->events |= CEV_AUDITION_OFF;
        return;
    }
    if (c->nav.help || c->modal) return;
    int midi = steps_key_midi(key_index, c->octave);
    page_t page = composer_page(c);
    int inst = audition_inst_index(c); /* before the cursor moves on */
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
        toast(c, "SONG HAS NO INSTRUMENT");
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
    c->form_cursor = -1;
    c->sec_cursor = -1;
    c->role_cursor = 0;
    c->sec_pat = -1;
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
    if (!c->modal && nav_tick(&c->nav, now_ms)) c->redraw |= CW_ALL;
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

int composer_modal(const composer_t *c) {
    return (int)c->modal;
}

const char *composer_modal_text(const composer_t *c) {
    return c->modal_name;
}

int composer_modal_caret(const composer_t *c) {
    return (int)c->modal_caret;
}

int composer_pattern_solo(const composer_t *c) {
    return (c->solo && composer_page(c) == PG_PATTERN) ? 1 : 0;
}

const char *composer_toast(const composer_t *c, uint32_t now_ms) {
    if (!c->toast_on) return 0;
    if ((uint32_t)(now_ms - c->toast_at) >= COMPOSER_TOAST_MS) return 0;
    return c->toast;
}
