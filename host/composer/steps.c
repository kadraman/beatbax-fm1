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

#include "steps.h"
#include "bax_libc.h"

static const char *const k_semi_names[12] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

size_t steps_token_advance(const bax_pat_token_t *tok) {
    switch (tok->kind) {
        case BAX_TOKEN_REST:
        case BAX_TOKEN_HOLD:
            return 1;
        case BAX_TOKEN_NOTE:
            return tok->duration > 1 ? (size_t)tok->duration : 1;
        case BAX_TOKEN_INLINE_VOL:
            return 0;
        case BAX_TOKEN_INLINE_INST:
            /* "inst X" and "inst(...)" switch instrument and advance 0; any other
             * INLINE_INST token is a named instrument hit and advances 1. */
            if (strncmp(tok->text, "inst ", 5) == 0 || strncmp(tok->text, "inst(", 5) == 0) {
                return 0;
            }
            return 1;
        default:
            return 1;
    }
}

size_t steps_pattern_length(const bax_pattern_t *pat) {
    size_t total = 0;
    for (size_t i = 0; i < pat->token_count; i++) {
        total += steps_token_advance(&pat->tokens[i]);
    }
    return total;
}

size_t steps_layout(const bax_pattern_t *pat, step_cell_t *cells, size_t cap) {
    return steps_layout_range(pat, 0, cells, cap);
}

size_t steps_layout_range(const bax_pattern_t *pat, size_t first, step_cell_t *cells, size_t cap) {
    size_t step = 0;
    uint8_t pending = 0;
    for (size_t i = 0; i < pat->token_count; i++) {
        const bax_pat_token_t *tok = &pat->tokens[i];
        size_t adv = steps_token_advance(tok);
        if (adv == 0) {
            pending |= (tok->kind == BAX_TOKEN_INLINE_VOL) ? STEP_F_VOL : STEP_F_INST;
            continue;
        }
        int midi = -1;
        uint8_t kind = STEP_REST;
        if (tok->kind == BAX_TOKEN_HOLD) {
            kind = STEP_HOLD;
        } else if (tok->kind == BAX_TOKEN_NOTE) {
            kind = STEP_NOTE;
            midi = steps_midi_from(tok->semitone, tok->octave);
        } else if (tok->kind == BAX_TOKEN_INLINE_INST) {
            kind = STEP_HIT;
        }
        for (size_t k = 0; k < adv; k++) {
            size_t at = step + k;
            if (cells && at >= first && at - first < cap) {
                step_cell_t *c = &cells[at - first];
                c->tok = (uint16_t)i;
                c->span = (uint16_t)adv;
                if (k == 0) {
                    c->kind = kind;
                    c->midi = (int16_t)midi;
                    c->flags = pending;
                    if (kind == STEP_NOTE && tok->effect_name[0] != '\0') c->flags |= STEP_F_FX;
                } else {
                    c->kind = STEP_CONT;
                    c->midi = (int16_t)midi;
                    c->flags = 0;
                }
            }
        }
        pending = 0;
        step += adv;
    }
    return step;
}

size_t steps_page_count(size_t total_steps) {
    if (total_steps == 0) return 1;
    return (total_steps + STEPS_PER_PAGE - 1) / STEPS_PER_PAGE;
}

size_t steps_page_of(size_t step) {
    return step / STEPS_PER_PAGE;
}

size_t steps_page_first(size_t page) {
    return page * STEPS_PER_PAGE;
}

int steps_midi_from(int semitone, int octave) {
    if (semitone < 0 || octave < 0) return -1;
    return (octave + 1) * 12 + semitone;
}

void steps_midi_name(int midi, char *buf) {
    if (midi < STEPS_MIDI_MIN) midi = STEPS_MIDI_MIN;
    if (midi > STEPS_MIDI_MAX) midi = STEPS_MIDI_MAX;
    const char *s = k_semi_names[midi % 12];
    size_t n = 0;
    while (s[n]) {
        buf[n] = s[n];
        n++;
    }
    buf[n++] = (char)('0' + (midi / 12 - 1));
    buf[n] = '\0';
}

int steps_parse_note(const char *text, int *midi_out) {
    static const int base[7] = { 9, 11, 0, 2, 4, 5, 7 }; /* A B C D E F G */
    const char *p = text;
    if (*p < 'A' || *p > 'G') return 0;
    int semi = base[*p - 'A'];
    p++;
    if (*p == '#') { semi++; p++; }
    else if (*p == 'b') { semi--; p++; }
    if (*p < '0' || *p > '9') return 0;
    int octave = *p - '0';
    p++;
    if (*p != '\0') return 0;
    if (semi >= 12) { semi -= 12; octave++; }
    else if (semi < 0) { semi += 12; octave--; }
    if (octave < 0) return 0;
    int midi = steps_midi_from(semi, octave);
    if (midi < STEPS_MIDI_MIN || midi > STEPS_MIDI_MAX) return 0;
    if (midi_out) *midi_out = midi;
    return 1;
}

int steps_key_midi(int key_index, int octave_shift) {
    int midi = 53 + key_index + 12 * octave_shift;
    if (midi < STEPS_MIDI_MIN) midi = STEPS_MIDI_MIN;
    if (midi > STEPS_MIDI_MAX) midi = STEPS_MIDI_MAX;
    return midi;
}
