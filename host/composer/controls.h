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
 * Panel control map for the composer (feature 005, decisions D2-D4).
 *
 * Everything here is data plus lookups:
 *   - the raw button id -> logical button table (D2; only OCT-, OCT+ and PLAY
 *     are identified today, the rest is hardware task T034),
 *   - the encoder roles (D3),
 *   - for every page and every control the job it has, or an explicit "unused
 *     here" flag. ui.md: no control may be silent. tools/test-composer verifies
 *     the table is total.
 *
 * The same table feeds the on-screen help card, the K1-K4 labels and
 * docs/ui/controls-matrix.md.
 */

#ifndef BAX_COMPOSER_CONTROLS_H
#define BAX_COMPOSER_CONTROLS_H

#include <stdint.h>

#include "nav.h"
#include "song_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Logical buttons (the 14 labels present on the device; T034). */
typedef enum {
    BTN_SEQ = 0,
    BTN_HOME,
    BTN_SELECT,
    BTN_ENV,
    BTN_LFO,
    BTN_FX,
    BTN_ARP,
    BTN_GLO,
    BTN_OCT_DOWN,
    BTN_OCT_UP,
    BTN_EDIT,
    BTN_PLAY,
    BTN_REC,
    BTN_SAVE,
    BTN_COUNT,
    BTN_NONE = -1
} ctl_button_t;

/* Felucca reports 14 button ids (FM1 matrix ids 0..13). */
#define CTL_RAW_BUTTONS 14

/* Raw id -> logical button, or BTN_NONE when the id has not been identified yet. */
ctl_button_t ctl_button_from_raw(int raw_id);
extern const int8_t ctl_raw_button_map[CTL_RAW_BUTTONS];

/* Encoders: the raw Felucca encoder id equals the enum value (D3). */
typedef enum {
    ENC_K1 = 0,
    ENC_K2,
    ENC_K3,
    ENC_K4,
    ENC_CURSOR, /* move the cursor */
    ENC_PAGE,   /* page / scroll */
    ENC_FINE,   /* fine / coarse value step */
    ENC_COUNT
} ctl_encoder_t;

#define CTL_NOTE_KEYS 27 /* note keys 0..26: F3 (MIDI 53) .. G5 (MIDI 79) */

typedef enum {
    CTL_BUTTON = 0,
    CTL_ENCODER,
    CTL_NOTE_KEY,
    CTL_MASTER
} ctl_kind_t;

typedef struct {
    uint8_t kind;  /* ctl_kind_t */
    uint8_t index; /* ctl_button_t / ctl_encoder_t (0 for keys and master) */
} ctl_control_t;

typedef struct {
    const char *label; /* what the control does here; never NULL or empty */
    uint8_t unused;    /* 1: the control has no meaning on this page (UI says so) */
} ctl_job_t;

/* What the labels and jobs depend on beyond the page itself (feature 013).
 *
 *   voice      - bax_voice_type_t of the focused instrument (0 = unknown); only
 *                pages whose K1-K4 labels follow the instrument use it.
 *   structured - non-zero when the Song or Sequence page is drawing the
 *                section/form builder. Both pages have two shapes, so both have
 *                two maps: classic Song K1-K4 = TEMPO, STEPS/BAR, CHANNEL,
 *                INSTRUMENT; classic Sequence K2/K3 = OCTAVE, BIND SEQ; and
 *                structured Song K1-K4 = PATTERN/INSTRUMENT/TEMPO/FORM with
 *                CURSOR = SECTION and PAGE = ROLE, structured Sequence =
 *                PATTERN only (feature 015: a section part carries no per-tile
 *                octave and no sequence binding).
 *
 * `NULL` means { BAX_VOICE_PULSE1, 0 } (pulse voice, classic song). */
typedef struct {
    int voice;
    int structured;
    int sweep_view; /* ENV page on Pulse 1: 1 = sweep editor, 0 = envelope */
} ctl_ctx_t;

/* Job of a control on a page. Total: every page x control has an entry. */
ctl_job_t ctl_job(page_t page, ctl_control_t control, const ctl_ctx_t *ctx);

/* K1-K4 labels (k = 0..3) for a page, resolved for the current context. */
const char *ctl_knob_label(page_t page, int k, const ctl_ctx_t *ctx);

const char *ctl_button_name(ctl_button_t b);
const char *ctl_control_name(ctl_control_t control);

/* Help card: CTL_HELP_LINES lines per page. Line i describes help_control(i). */
#define CTL_HELP_LINES 23
ctl_control_t ctl_help_control(int line);

/* Text shown when a control with no job on the page is used. Writes e.g.
 * "PAGE: UNUSED ON GAME BOY" into buf. */
void ctl_unused_text(page_t page, ctl_control_t control, const ctl_ctx_t *ctx,
                     char *buf, int cap);

#ifdef __cplusplus
}
#endif

#endif /* BAX_COMPOSER_CONTROLS_H */
