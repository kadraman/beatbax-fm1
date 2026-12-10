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
 * Screen renderers (feature 005, T012 / T020-T024 / T030).
 *
 * screens_render() draws the whole current page of the composer into a cell
 * grid: a title bar, the page body, the K1-K4 label strip, and a message line.
 * While HOME is held it draws the help card for the page instead of the body.
 * The firmware then sends only the cells that changed (grid_flush), so the
 * redraw cost follows what changed, not the page size (FR-007).
 *
 *   row 0         title bar: page name, EDIT, octave, transport
 *   rows 1-13     body
 *   rows 14-17    K1-K4: label and live value
 *   rows 18-19    toast (wrapped at a word to two rows), or the hint on row 18
 *
 * Pure function of (composer state, time): no hardware, no allocation.
 */

#ifndef BAX_COMPOSER_SCREENS_H
#define BAX_COMPOSER_SCREENS_H

#include <stdint.h>

#include "composer.h"
#include "grid.h"
#include "canvas.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SCREEN_BODY_FIRST_ROW 1
#define SCREEN_BODY_ROWS 13
#define SCREEN_KNOB_FIRST_ROW 14
#define SCREEN_MESSAGE_ROW 18 /* first of two message rows */
#define SCREEN_HELP_FOOT_ROW 19

/* Rows of help per card; the help view cycles cards while HOME is held. A control
 * (its name and its wrapped job) never straddles two cards. */
#define HELP_LINES_PER_CARD 18
#define HELP_CARD_PAGE_MS 2000u
int help_card_count(const composer_t *c);

/* Draw the current page (or its help card) into `g`. */
void screens_render(const composer_t *c, grid_t *g, uint32_t now_ms);

/* Draw the current page into the pixel canvas `cv` (feature 005 D9). The
 * grid-based screens_render remains for compatibility; this is the graphical
 * renderer path. Its title bar is the same four items as the grid's (page
 * name, EDIT, octave shift, transport) with the transport drawn as an icon
 * (play triangle / stop square) followed by the word PLAY or STOP, and the
 * octave spelled "OCT+0" so it cannot be read as a number. */
void screens_render_canvas(const composer_t *c, canvas_t *cv, uint32_t now_ms);

/* Live value of knob k (0..3) on the current page, e.g. "12.5%" or "C4". Never empty. */
void screens_knob_value(const composer_t *c, int k, char *buf, int cap);

#ifdef __cplusplus
}
#endif

#endif /* BAX_COMPOSER_SCREENS_H */
