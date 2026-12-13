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
 * Composer controller (feature 005).
 *
 * Ties the navigation state machine, the control map and the edit operations
 * into one object the firmware (and the host tests) drive with plain input
 * events. It owns no hardware: the firmware feeds button/encoder/key events in,
 * then reads back
 *   - what to redraw  (composer_t.redraw, CW_* bits),
 *   - what to do      (composer_take_events(): play toggle, audition on/off,
 *                      model changed, mix changed),
 *   - the toast text  (composer_toast()).
 *
 * The song model is edited in place through edit.h, so the model written by
 * the canonical writer is always what the screens show.
 */

#ifndef BAX_COMPOSER_H
#define BAX_COMPOSER_H

#include <stdint.h>

#include "controls.h"
#include "edit.h"
#include "nav.h"
#include "song_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What to redraw (dirty regions; FR-007). */
#define CW_ALL 0x01u    /* whole screen: page or screen changed, help card toggled */
#define CW_BODY 0x02u   /* the page body (grid, tiles, graphs) */
#define CW_KNOBS 0x04u  /* the K1-K4 strip */
#define CW_TOAST 0x08u  /* the message line */
#define CW_STATUS 0x10u /* transport / octave / modifier indicators */

/* Events for the firmware (composer_take_events). */
#define CEV_PLAY_TOGGLE 0x01u   /* PLAY pressed: start or stop transport */
#define CEV_AUDITION_ON 0x02u   /* start auditioning audition_midi on audition_inst */
#define CEV_AUDITION_OFF 0x04u  /* stop the audition note */
#define CEV_MODEL_CHANGED 0x08u /* the song changed: recompile before the next PLAY */
#define CEV_MIX_CHANGED 0x10u   /* mute/solo changed: re-read composer_audible_mask() */
#define CEV_SONG_RESET 0x20u    /* the model was replaced (NEW SONG): drop the old blob */

#define COMPOSER_TOAST_MS 2000u
#define COMPOSER_TOAST_LEN 40

/* Movement pages (features 014/015). One PAGE click moves the instrument
 * selection by INSTR_PER_PAGE and walks the wave editor by
 * WAVE_SAMPLES_PER_PAGE samples. The wave graph always draws the whole wave
 * (16 or 32 samples), so PAGE is a fast walk, not a hidden window. */
#define INSTR_PER_PAGE 8
#define WAVE_SAMPLES_PER_PAGE 16

/* A dialog drawn over the page body (feature 012). */
typedef enum {
    COMPOSER_MODAL_NONE = 0,
    COMPOSER_MODAL_NEW_PATTERN, /* "create a new pattern?" — SELECT = yes, HOME = no */
    COMPOSER_MODAL_NEW_SECTION, /* "add a section to this form?" — SELECT = yes, HOME = no */
    COMPOSER_MODAL_PICK_PATTERN, /* sequence insert: pick an existing pattern or NEW */
    COMPOSER_MODAL_RENAME,      /* pattern name entry — SELECT = ok, HOME = cancel */
    COMPOSER_MODAL_PICK_WAVE,   /* wave preset list — SELECT = choose, HOME = cancel */
    COMPOSER_MODAL_CONFIRM_WAVE, /* "replace wave?" — SELECT = yes, HOME = keep */
    COMPOSER_MODAL_NEW_INSTRUMENT, /* type picker — CURSOR/PAGE pick, SELECT = create */
    COMPOSER_MODAL_DELETE_INSTRUMENT /* "delete instrument?" — SELECT = yes, HOME = keep */
} composer_modal_t;

/* Characters the rename dialog cycles through, in this order. */
#define COMPOSER_RENAME_CHARS "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_"
#define COMPOSER_RENAME_MAX 24 /* fits the dialog card at 8 px per character */

typedef struct {
    bax_song_t *song;
    nav_t nav;
    mix_state_t mix;

    /* Selection */
    uint8_t channel;       /* 0..3 */
    int16_t pat;           /* pattern shown on Pattern / FX, -1 none */
    int16_t inst;          /* instrument shown on Instrument pages, -1 none */
    uint16_t step;         /* Pattern cursor (0..total; total = append position) */
    uint16_t tile;         /* Chain cursor */
    uint8_t wave_cursor;   /* Wave drawing cursor 0..31 */
    uint8_t wave_scroll;   /* first visible wave sample (0..16) */
    int16_t vib_eff;       /* vibrato effect on the LFO page, -1 none */
    int16_t arp_eff;       /* arpeggio effect on the ARP page, -1 none */
    uint8_t fx_pick;       /* FX picker highlight: 0 none, 1.. = n-th named effect */

    /* Feature 012: section/form builder state */
    int16_t form_cursor;   /* index into song->forms[], -1 none */
    int16_t sec_cursor;    /* index within the form's section_names[], -1 none */
    uint8_t role_cursor;   /* 0..3: mel/harm/bass/perc */
    int16_t sec_pat;       /* pattern index within the role part, -1 = append */

    /* Panel state */
    int8_t octave;         /* OCT-/OCT+ shift, in octaves (-3..+3) */
    uint8_t coarse;        /* ENC_FINE: 0 fine (x1), 1 coarse (x5) */
    uint8_t edit_down;     /* EDIT held */
    uint8_t playing;       /* transport (set by the firmware) */
    uint8_t master;        /* MASTER pot 0..255 (display only) */
    uint32_t play_pos;     /* playhead position in frames (set by the firmware) */
    uint32_t play_total;   /* song length in frames; 0 when unknown */

    /* Output */
    uint8_t redraw;        /* CW_* */
    uint8_t events;        /* CEV_* */
    int audition_midi;
    int audition_inst;     /* instrument index for the audition note */
    char toast[COMPOSER_TOAST_LEN];
    uint32_t toast_at;
    uint8_t toast_on;
    uint8_t new_song_arm;   /* NEW SONG confirm armed */
    uint32_t new_song_at;   /* when armed (ms) */
    uint8_t solo;          /* PLAY auditions just the current pattern */
    uint8_t modal;         /* composer_modal_t: dialog over the body */
    uint8_t rename_section; /* 1: the rename dialog edits the section, not a pattern */
    uint8_t rename_inst;    /* 1: the rename dialog edits the instrument */
    char modal_name[BAX_MAX_NAME_LEN]; /* rename buffer */
    uint8_t modal_caret;   /* rename caret / pick-list position */
    uint8_t modal_pick;    /* pending wave preset index for the confirm card */
    uint8_t env_sweep;     /* ENV page on Pulse 1: 0 envelope, 1 sweep view */
    char status[16];        /* persistent status line ("" = none), e.g. "MAX 1234 US" */
    uint32_t now;          /* last time seen (ms) */
} composer_t;

/* Start on the Song screen with channel 1 selected. `song` must outlive `c`. */
void composer_init(composer_t *c, bax_song_t *song);

/* Input events. `now_ms` is a free-running millisecond clock. */
void composer_raw_button(composer_t *c, int raw_id, int pressed, uint32_t now_ms);
void composer_button(composer_t *c, ctl_button_t b, int pressed, uint32_t now_ms);
void composer_encoder(composer_t *c, ctl_encoder_t e, int delta);
void composer_note_key(composer_t *c, int key_index, int pressed);
void composer_tick(composer_t *c, uint32_t now_ms);
void composer_set_master(composer_t *c, uint8_t level);
void composer_set_playing(composer_t *c, int playing);
/* Playhead for the Song screen: `pos` of `total` frames. Requests a status redraw when it moves a cell. */
void composer_set_playhead(composer_t *c, uint32_t pos, uint32_t total);

/* Effect picker list used by the FX page: entry 0 is "none" (empty name), then every named effect. */
size_t composer_fx_count(const bax_song_t *song);
const char *composer_fx_name(const bax_song_t *song, size_t n);

/* Returns CEV_* bits and clears them. */
uint8_t composer_take_events(composer_t *c);

/* Show a message on the message rows for COMPOSER_TOAST_MS (the firmware uses it for
 * compile progress and refusals). Text longer than COMPOSER_TOAST_LEN - 1 is cut. */
void composer_message(composer_t *c, const char *text);

/* Current toast text, or NULL when none is showing at `now_ms`. */
const char *composer_toast(const composer_t *c, uint32_t now_ms);

/* Voice type (bax_voice_type_t) of the instrument shown on instrument pages (0 if none). */
int composer_voice(const composer_t *c);

/* Channels that sound under the current mute/solo state (bit n = channel n). */
uint8_t composer_audible_mask(const composer_t *c);

/* Page currently shown. */
page_t composer_page(const composer_t *c);

/* The dialog currently over the page body (COMPOSER_MODAL_NONE when none). */
int composer_modal(const composer_t *c);

/* Rename dialog text and caret ("" / 0 when the dialog is closed). */
const char *composer_modal_text(const composer_t *c);
int composer_modal_caret(const composer_t *c);

/* 1 when PLAY auditions only the pattern on screen, 0 when it plays the song. */
int composer_pattern_solo(const composer_t *c);

#ifdef __cplusplus
}
#endif

#endif /* BAX_COMPOSER_H */
