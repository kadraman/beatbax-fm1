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
 * Step math for the Pattern screen (feature 005).
 *
 * A pattern is a flat token list. The Pattern screen shows it as a grid of
 * step cells: one cell per step the pattern advances. This module maps tokens
 * to cells and back, and converts between MIDI numbers and note text. It is
 * portable C with no LCD, Felucca or libc-stdio dependency.
 *
 * Step rules (they mirror gb_expand.c / expand_pattern):
 *   rest "." and hold "-"      advance 1 step
 *   note                       advances its `duration` steps (":N", default 1)
 *   named instrument hit       advances 1 step
 *   "inst X" / "inst(...)" and "vol:N" tokens advance 0 steps (they modify the
 *   next cell, so they have no cell of their own)
 */

#ifndef BAX_COMPOSER_STEPS_H
#define BAX_COMPOSER_STEPS_H

#include <stddef.h>
#include <stdint.h>

#include "song_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The Pattern screen shows this many step columns per page. */
#define STEPS_PER_PAGE 16

/* Notes the grid can name: C0 (12) .. B8 (119). C4 = 60, F3 = 53 (lowest panel key). */
#define STEPS_MIDI_MIN 12
#define STEPS_MIDI_MAX 119

typedef enum {
    STEP_REST = 0,
    STEP_HOLD,
    STEP_NOTE,
    STEP_HIT,  /* named instrument hit, e.g. "closed_hat" */
    STEP_CONT  /* continuation of a note whose duration is longer than 1 */
} step_kind_t;

#define STEP_F_INST 0x01 /* an "inst ..." token precedes this cell */
#define STEP_F_VOL 0x02  /* a "vol:N" token precedes this cell */
#define STEP_F_FX 0x04   /* the note carries an effect */

typedef struct {
    uint8_t kind;   /* step_kind_t */
    uint8_t flags;  /* STEP_F_* (head cells only) */
    uint16_t tok;   /* index of the owning token in pat->tokens */
    uint16_t span;  /* steps covered by the owning token (head and continuation) */
    int16_t midi;   /* STEP_NOTE / STEP_CONT: MIDI note; otherwise -1 */
} step_cell_t;

/* Steps a single token advances (0 for inst/vol tokens). Durations below 1 count as 1. */
size_t steps_token_advance(const bax_pat_token_t *tok);

/* Total steps in the pattern. */
size_t steps_pattern_length(const bax_pattern_t *pat);

/*
 * Lay the pattern out as step cells. Returns the total step count; writes
 * min(total, cap) cells. `cells` may be NULL to only count.
 */
size_t steps_layout(const bax_pattern_t *pat, step_cell_t *cells, size_t cap);

/*
 * Same, but writes the cells for steps [first, first + cap) into cells[0..cap).
 * Cells past the end of the pattern are left untouched. Returns the total step
 * count. The Pattern screen uses this to fetch one page.
 */
size_t steps_layout_range(const bax_pattern_t *pat, size_t first, step_cell_t *cells, size_t cap);

/* Page math. A page holds STEPS_PER_PAGE steps; an empty pattern has one page. */
size_t steps_page_count(size_t total_steps);
size_t steps_page_of(size_t step);
size_t steps_page_first(size_t page);

/* MIDI <-> (semitone 0..11, octave) as the song model stores them. C4 = 60. */
int steps_midi_from(int semitone, int octave);

/* "C4", "C#4", "A#7": writes up to 4 chars plus NUL into buf (size >= 5). */
void steps_midi_name(int midi, char *buf);

/* Strict note text "[A-G][#b]?[0-9]" (what the grid itself writes plus flats). */
int steps_parse_note(const char *text, int *midi_out);

/* Note-key index n (0 = lowest panel key, F3) to MIDI at the given octave shift. */
int steps_key_midi(int key_index, int octave_shift);

#ifdef __cplusplus
}
#endif

#endif /* BAX_COMPOSER_STEPS_H */
