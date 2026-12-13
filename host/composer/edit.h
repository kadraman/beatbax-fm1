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
 * Model edit operations for the graphical composer (feature 005).
 *
 * Every operation mutates the shared song model (feature 002 / 009) and leaves
 * it writable by the canonical writer: write -> parse -> write is idempotent
 * after any sequence of edits. Operations never invent `.bax` syntax and never
 * simplify a song to make an edit fit. When a construct cannot be edited
 * safely the operation changes nothing and returns a *named* refusal; the UI
 * shows edit_status_text() on screen.
 *
 * All operations take indices (not pointers) because adding an entity can
 * reallocate the model's arrays.
 *
 * Portable C: no LCD, Felucca or stdio dependency. Allocation goes through
 * bax_malloc / bax_realloc / bax_free.
 */

#ifndef BAX_COMPOSER_EDIT_H
#define BAX_COMPOSER_EDIT_H

#include <stddef.h>
#include <stdint.h>

#include "song_model.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    EDIT_OK = 0,
    EDIT_NOMEM,          /* the allocator could not satisfy the edit; the model is unchanged */
    EDIT_RANGE,          /* an index or value is outside what the edit supports */
    EDIT_NOT_FOUND,      /* a named entity does not exist */
    EDIT_WRONG_VOICE,    /* the parameter does not exist on this voice type */
    EDIT_PAT_SYNTAX,     /* pattern RHS uses repeats/groups/modifiers the grid cannot show */
    EDIT_PAT_TOKEN,      /* pattern holds a token the grid cannot represent */
    EDIT_INSIDE_NOTE,    /* the step is inside a longer note; edit its first step */
    EDIT_OVERLAP,        /* a longer note would overwrite the next note or hit */
    EDIT_NOT_NOTE,       /* the step is not a note */
    EDIT_SEQ_REPEAT,     /* sequence item uses a repeat the tile editor cannot change */
    EDIT_CHANNEL_ROLE,   /* channel uses a role/form binding */
    EDIT_CHANNEL_PAT,    /* channel is bound with `pat`, not `seq` */
    EDIT_CHANNEL_MULTI,  /* channel plays more than one sequence */
    EDIT_CHANNEL_MODS,   /* the channel's sequence reference carries modifiers */
    EDIT_NO_SEQUENCE,    /* the channel has no sequence */
    EDIT_SCALE_UNKNOWN,  /* the song's scale root/mode is not one this page can edit */
    EDIT_EFFECT_PARAMS,  /* the effect has parameters this page cannot edit */
    /* Feature 012: section/form builder refusals */
    EDIT_NOT_SECTIONAL,  /* song uses classic model, not structured */
    EDIT_SECTION_SHAPE,  /* section has non-default role names or modifiers */
    EDIT_FORM_MODS,      /* form has modifiers the builder cannot represent */
    EDIT_NO_FORM,        /* song has no form */
    EDIT_NO_SECTION,     /* song has no sections */
    EDIT_NAME_SHAPE,     /* a name must be A-Z, 0-9 or _ and not start with a digit */
    EDIT_NAME_TAKEN,     /* another entity already uses that name */
    EDIT_SECTION_USED,   /* a form still lists the section, so it cannot be removed */
    EDIT_INST_IN_USE,    /* the instrument is referenced, so it cannot be deleted */
    EDIT_NAME_LONG,      /* the name cannot be written inside an `inst(...)` token */
    EDIT_STATUS_COUNT
} edit_status_t;

/* Short, screen-sized reason text for a status ("" for EDIT_OK). */
const char *edit_status_text(edit_status_t status);

/* ---- Limits (UI ranges, not language limits) ---- */
#define EDIT_BPM_MIN 30
#define EDIT_BPM_MAX 300
#define EDIT_SPB_MIN 1
#define EDIT_SPB_MAX 64
#define EDIT_PAT_MAX_STEPS 256
#define EDIT_NOTE_MAX_DURATION 64
#define EDIT_OCT_OFFSET_MIN (-3)
#define EDIT_OCT_OFFSET_MAX 3
#define EDIT_VOL_MAX 15
#define EDIT_LENGTH_MAX 63
#define EDIT_PAT_DEFAULT_STEPS 16
#define EDIT_NA (-1000000) /* edit_inst_get(): parameter not applicable */

/* ---- Song ---- */

/*
 * Build a valid empty Game Boy song in `song` (which must be freshly
 * bax_song_init'ed or bax_song_free'd): four instruments (pulse1, pulse2,
 * wave, noise), four rest patterns, four sequences and the four channel
 * bindings. It writes canonical .bax that `beatbax verify` accepts.
 */
edit_status_t edit_new_song(bax_song_t *song);

edit_status_t edit_set_bpm(bax_song_t *song, int bpm);
edit_status_t edit_adjust_bpm(bax_song_t *song, int delta);
edit_status_t edit_set_steps_per_bar(bax_song_t *song, int steps_per_bar);
edit_status_t edit_adjust_steps_per_bar(bax_song_t *song, int delta);

/*
 * Scale page. Roots and modes are fixed lists the `beatbax verify` oracle
 * accepts. root_idx -1 means "no scale directive".
 */
#define EDIT_SCALE_ROOTS 12
#define EDIT_SCALE_MODES 9
extern const char *const edit_scale_root_names[EDIT_SCALE_ROOTS];
extern const char *const edit_scale_mode_names[EDIT_SCALE_MODES];

/* Reads the song's scale. Returns EDIT_OK (root_idx -1 when unset) or EDIT_SCALE_UNKNOWN. */
edit_status_t edit_scale_get(const bax_song_t *song, int *root_idx, int *mode_idx);
edit_status_t edit_scale_set(bax_song_t *song, int root_idx, int mode_idx);
edit_status_t edit_scale_adjust_root(bax_song_t *song, int delta);
edit_status_t edit_scale_adjust_mode(bax_song_t *song, int delta);

/* ---- Instruments ---- */

typedef enum {
    IP_DUTY = 0,    /* pulse: 12.5 / 25 / 50 / 75 % (list step) */
    IP_VOL,         /* pulse, noise: vol= 0..15 (-1 unset); wave: same as IP_WAVE_VOL */
    IP_LENGTH,      /* any voice: length= 0..63 (-1 unset) */
    IP_ENV_LEVEL,   /* pulse, noise: 0..15 */
    IP_ENV_DIR,     /* pulse, noise: 0 down, 1 up, 2 flat */
    IP_ENV_PERIOD,  /* pulse, noise: 0..7 */
    IP_WAVE_VOL,    /* wave: 0 / 25 / 50 / 100 (list step) */
    IP_NOISE_WIDTH, /* noise: 7 / 15 */
    IP_WAVE_SAMPLE, /* wave: sample `arg` 0..31 */
    IP_SWEEP_PRESENT, /* pulse 1: sweep on/off */
    IP_SWEEP_TIME,  /* pulse 1: 0..7 */
    IP_SWEEP_DIR,   /* pulse 1: 0 up, 1 down */
    IP_SWEEP_SHIFT, /* pulse 1: 0..7 */
    IP_COUNT
} edit_inst_param_t;

/* Current value, or EDIT_NA when the parameter does not apply to this voice. */
int edit_inst_get(const bax_song_t *song, size_t inst, edit_inst_param_t param, int arg);
edit_status_t edit_inst_adjust(bax_song_t *song, size_t inst, edit_inst_param_t param, int arg, int delta);

/* Set the whole Pulse 1 sweep in one step (the dialog applies it atomically).
 * Other voices refuse with EDIT_WRONG_VOICE; time/shift are clamped to 0..7. */
edit_status_t edit_inst_set_sweep(bax_song_t *song, size_t inst, int present,
                                  int time, int direction, int shift);

/* Add a default instrument of `type` (`INSTn`) and return its index. Pulse
 * instruments get duty 50, noise width 15, wave the default triangle; pulse and
 * noise get a constant 15 envelope so the new instrument sounds immediately. */
edit_status_t edit_inst_new_type(bax_song_t *song, bax_voice_type_t type, size_t *idx_out);

/* Add a default Pulse 1 instrument (kept for callers from feature 016). */
edit_status_t edit_inst_new(bax_song_t *song, size_t *idx_out);

/* Rename an instrument and every reference to it: channel defaults, sequence
 * `:inst(...)` overrides, `channel auto ... inst=` lists and pattern hit /
 * `inst <name>` tokens. Refuses a pattern whose raw RHS cannot be regenerated
 * from its tokens (repeat/group), so a rename never simplifies a song. */
edit_status_t edit_inst_rename(bax_song_t *song, size_t inst, const char *name);

/* Number of references to the instrument (channel defaults, sequence
 * overrides, auto-form inst lists, pattern hit / inst-switch tokens). */
int edit_inst_in_use(const bax_song_t *song, size_t inst);

/* Remove an unused instrument. Returns EDIT_INST_IN_USE when any reference
 * exists; the model is unchanged in that case. */
edit_status_t edit_inst_delete(bax_song_t *song, size_t inst);

/* Wave drawing presets: 0 triangle, 1 saw, 2 square, 3 sine (16 samples, 0..15). */
#define EDIT_WAVE_PRESETS 11
/* The bank index used to initialise a new song's wave (TRIANGLE). */
#define EDIT_WAVE_DEFAULT 5
extern const char *const edit_wave_preset_names[EDIT_WAVE_PRESETS];

/* Index of the preset this instrument's wave equals, or -1 for a hand-drawn wave. */
int edit_wave_preset_match(const bax_song_t *song, size_t inst);

/* One sample (0..31) of a built-in wave preset (for the picker preview). */
uint8_t edit_wave_preset_sample(int preset, int i);

/* The four Game Boy duty settings, percent x 1000: 12.5 / 25 / 50 / 75 %.
 * One source of truth for the edit step and the Instrument page's duty rail. */
#define EDIT_DUTY_COUNT 4
extern const int32_t edit_duty_values[EDIT_DUTY_COUNT];
edit_status_t edit_inst_wave_preset(bax_song_t *song, size_t inst, int preset);

/* ---- Effects (named effects only; inline `<vib:...>` expressions are never edited) ---- */

/* Number of named (non-inline) effects of `type`, and the nth one's index (-1 if none). */
size_t edit_effect_count(const bax_song_t *song, bax_effect_type_t type);
int edit_effect_nth(const bax_song_t *song, bax_effect_type_t type, size_t n);

/* Create a named effect with default parameters (vib:3,6,sine or arp:4,7). */
edit_status_t edit_effect_new(bax_song_t *song, bax_effect_type_t type, size_t *idx_out);

#define EDIT_VIB_WAVES 4
extern const char *const edit_vib_wave_names[EDIT_VIB_WAVES];
/* which: 0 depth (0..15), 1 rate (1..15), 2 waveform index. EDIT_NA if not a vibrato. */
int edit_vib_get(const bax_song_t *song, size_t eff, int which);
edit_status_t edit_vib_adjust(bax_song_t *song, size_t eff, int which, int delta);

/* which: 0, 1, 2 = semitone offsets (0..24; the third is optional, 0 = off). */
int edit_arp_get(const bax_song_t *song, size_t eff, int which);
edit_status_t edit_arp_adjust(bax_song_t *song, size_t eff, int which, int delta);

/* ---- Patterns ---- */

/* OK when the pattern can be edited step by step; otherwise the named refusal. */
edit_status_t edit_pattern_editable(const bax_song_t *song, size_t pat);

edit_status_t edit_pattern_new(bax_song_t *song, size_t *idx_out);

/* Drop the last pattern, for a caller that created it and then could not insert
 * it. Only the tail is accepted: nothing can reference a pattern created in the
 * same commit, so the counts stay consistent. */
edit_status_t edit_pattern_discard(bax_song_t *song, size_t pat);

edit_status_t edit_pattern_resize(bax_song_t *song, size_t pat, size_t steps);

edit_status_t edit_pattern_set_note(bax_song_t *song, size_t pat, size_t step, int midi);
edit_status_t edit_pattern_set_rest(bax_song_t *song, size_t pat, size_t step);
edit_status_t edit_pattern_set_hold(bax_song_t *song, size_t pat, size_t step);
/* Named instrument hit (`name` must be an instrument in the song). */
edit_status_t edit_pattern_set_hit(bax_song_t *song, size_t pat, size_t step, const char *name);
edit_status_t edit_pattern_set_duration(bax_song_t *song, size_t pat, size_t step, int duration);
/* `name` NULL or "" clears; otherwise a declared effect. The step must be a note. */
edit_status_t edit_pattern_set_effect(bax_song_t *song, size_t pat, size_t step, const char *name);
/* Move the note at `step` by `semitones` (clamped to the grid range). */
edit_status_t edit_pattern_nudge(bax_song_t *song, size_t pat, size_t step, int semitones);

/* Replace entry `ch` of the structured song's per-channel instrument list. */
edit_status_t edit_auto_form_set_inst(bax_song_t *song, int ch, const char *name);

/* Index of the instrument for channel `ch` in the auto-form list, or -1. */
int edit_auto_form_inst_index(const bax_song_t *song, int ch);

/* The note at `step` gets its own instrument switch (`inst <name>` before the
 * head token). An empty name clears it. Only a note's first step can carry one. */
edit_status_t edit_pattern_set_inst(bax_song_t *song, size_t pat, size_t step, const char *name);

/* The instrument switch in force at `step` ("" = the channel default). */
const char *edit_pattern_inst_at(const bax_pattern_t *pat, size_t step);

/* Rename a pattern and every reference to it (sequences, section role parts,
 * `channel => pat` lists). Refuses names the language cannot read back. */
edit_status_t edit_pattern_rename(bax_song_t *song, size_t pat, const char *name);

/* ---- Sequences / chain ---- */

edit_status_t edit_seq_new(bax_song_t *song, size_t *idx_out);
edit_status_t edit_seq_insert(bax_song_t *song, size_t seq, size_t pos, size_t pat);
edit_status_t edit_seq_remove(bax_song_t *song, size_t seq, size_t pos);
edit_status_t edit_seq_move(bax_song_t *song, size_t seq, size_t from, size_t to);
edit_status_t edit_seq_set_pattern(bax_song_t *song, size_t seq, size_t pos, size_t pat);
/* `:oct(N)` transform on a tile (0 removes it). */
edit_status_t edit_seq_set_oct(bax_song_t *song, size_t seq, size_t pos, int oct);

/* The sequence a channel plays, when it plays exactly one plain sequence. */
edit_status_t edit_channel_chain(const bax_song_t *song, int ch, size_t *seq_idx);
edit_status_t edit_channel_bind_seq(bax_song_t *song, int ch, size_t seq_idx);
edit_status_t edit_channel_set_inst(bax_song_t *song, int ch, size_t inst_idx);
/* Index of the channel's default instrument, or -1. */
int edit_channel_inst_index(const bax_song_t *song, int ch);
/* Index of the first pattern of the channel's sequence (or the channel's `pat`), or -1. */
int edit_channel_first_pattern(const bax_song_t *song, int ch);

/* ---- Song structure (feature 012): sections + forms ---- */

/* Whole-song structural editability. Returns EDIT_OK when the song's sections
   and forms can be represented by the builder; otherwise a named reason. */
edit_status_t edit_song_editable(const bax_song_t *song);

/* Classic -> structured migration. Creates one section with the four role
   parts (each containing the channel's first pattern), a form referencing
   that section, and channel auto routing.  The song MUST be classic
   (channel -> seq, no existing sections/forms/auto). */
edit_status_t edit_song_make_sectional(bax_song_t *song);

/* Section ops. Roles are fixed: 0=mel, 1=harm, 2=bass, 3=perc. */
edit_status_t edit_section_new(bax_song_t *song, size_t *idx_out);
edit_status_t edit_section_remove(bax_song_t *song, size_t sec);
/* Rename a section and every form reference to it (all or nothing). */
edit_status_t edit_section_rename(bax_song_t *song, size_t sec, const char *name);
edit_status_t edit_section_insert_pattern(bax_song_t *song, size_t sec, int role, size_t pos, size_t pat);
edit_status_t edit_section_remove_pattern(bax_song_t *song, size_t sec, int role, size_t pos);
edit_status_t edit_section_set_pattern(bax_song_t *song, size_t sec, int role, size_t pos, size_t pat);

/* Form ops. */
edit_status_t edit_form_new(bax_song_t *song, size_t *idx_out);
edit_status_t edit_form_insert(bax_song_t *song, size_t form, size_t pos, size_t sec);
edit_status_t edit_form_remove_at(bax_song_t *song, size_t form, size_t pos);
edit_status_t edit_form_move(bax_song_t *song, size_t form, size_t from, size_t to);

/* Channel auto routing. Sets `channel auto form <form_name> inst=<i1>|<i2>|<i3>|<i4>`
   using the four channel default instruments. */
edit_status_t edit_auto_form_set(bax_song_t *song, size_t form_idx);

/* Role names for section parts. Fixed order: mel, harm, bass, perc. */
#define EDIT_ROLE_COUNT 4
extern const char *const edit_role_names[EDIT_ROLE_COUNT];

/* Pattern count in a section's role part. 0 if the section or role doesn't exist. */
int edit_section_role_pattern_count(const bax_song_t *song, size_t sec, int role);

/* ---- Mix (transient monitoring state; never written to the song) ---- */

typedef struct {
    uint8_t mute; /* bit n set: channel n muted */
    uint8_t solo; /* bit n set: channel n soloed (at most one; solo is exclusive) */
} mix_state_t;

void mix_reset(mix_state_t *mix);
void mix_toggle_mute(mix_state_t *mix, int ch);
void mix_toggle_solo(mix_state_t *mix, int ch);
/* Channels that sound: the soloed channel if any (solo overrides mute), else
 * every channel minus muted ones. Bit n = channel n. */
uint8_t mix_audible_mask(const mix_state_t *mix);

#ifdef __cplusplus
}
#endif

#endif /* BAX_COMPOSER_EDIT_H */
