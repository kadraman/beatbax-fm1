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

#include "controls.h"
#include "bax_libc.h"

/*
 * D2: the raw-id table, filled by hardware task T034 (verified on a real FM-1).
 * The device has 14 buttons; this spec names 17 logical buttons, so PRESETS,
 * ALGORITHM and SCL do not exist on the panel (see spec D2/D4).
 */
const int8_t ctl_raw_button_map[CTL_RAW_BUTTONS] = {
    /* 0 */ BTN_OCT_DOWN,
    /* 1 */ BTN_OCT_UP,
    /* 2 */ BTN_FX,
    /* 3 */ BTN_SELECT,
    /* 4 */ BTN_ENV,
    /* 5 */ BTN_LFO,
    /* 6 */ BTN_EDIT,
    /* 7 */ BTN_GLO,
    /* 8 */ BTN_HOME,
    /* 9 */ BTN_SAVE,
    /* 10 */ BTN_ARP,
    /* 11 */ BTN_SEQ,
    /* 12 */ BTN_PLAY,
    /* 13 */ BTN_REC,
};

ctl_button_t ctl_button_from_raw(int raw_id) {
    if (raw_id < 0 || raw_id >= CTL_RAW_BUTTONS) return BTN_NONE;
    return (ctl_button_t)ctl_raw_button_map[raw_id];
}

static const char *const k_button_names[BTN_COUNT] = {
    "SEQ", "HOME", "SELECT", "ENV", "LFO", "FX", "ARP", "GLO",
    "OCT-", "OCT+", "EDIT", "PLAY", "REC", "SAVE"
};

static const char *const k_encoder_names[ENC_COUNT] = {
    "K1", "K2", "K3", "K4", "CURSOR", "PAGE", "FINE"
};

const char *ctl_button_name(ctl_button_t b) {
    if ((unsigned)b >= (unsigned)BTN_COUNT) return "?";
    return k_button_names[b];
}

const char *ctl_control_name(ctl_control_t c) {
    switch (c.kind) {
        case CTL_BUTTON: return ctl_button_name((ctl_button_t)c.index);
        case CTL_ENCODER: return c.index < ENC_COUNT ? k_encoder_names[c.index] : "?";
        case CTL_NOTE_KEY: return "KEYS";
        case CTL_MASTER: return "MASTER";
        default: return "?";
    }
}

ctl_control_t ctl_help_control(int line) {
    ctl_control_t c = { CTL_BUTTON, 0 };
    if (line < 0) return c;
    if (line < BTN_COUNT) {
        c.kind = CTL_BUTTON;
        c.index = (uint8_t)line;
    } else if (line < BTN_COUNT + ENC_COUNT) {
        c.kind = CTL_ENCODER;
        c.index = (uint8_t)(line - BTN_COUNT);
    } else if (line == BTN_COUNT + ENC_COUNT) {
        c.kind = CTL_NOTE_KEY;
        c.index = 0;
    } else {
        c.kind = CTL_MASTER;
        c.index = 0;
    }
    return c;
}

/* ------------------------------------------------------------------------ */
/* Per-page tables                                                           */
/* ------------------------------------------------------------------------ */

/* K1-K4 labels. Voice-dependent ones are patched in ctl_knob_label().
 * PG_SONG and PG_SEQUENCE hold the CLASSIC maps; the two shape-dependent pages
 * have their builder/section strips below (feature 013: the Song screen has two
 * shapes; feature 015: so does the Sequence screen). */
static const char *const k_knobs[PG_COUNT][4] = {
    /* PG_SONG       */ { "TEMPO", "STEPS/BAR", "CHANNEL", "INSTRUMENT" },
    /* PG_SEQUENCE   */ { "PATTERN", "OCTAVE", "BIND SEQ", "UNUSED HERE" },
    /* PG_PATTERN    */ { "NOTE", "LENGTH", "PATTERN", "EFFECT" },
    /* PG_INSTRUMENT */ { "@PRIMARY", "LEVEL", "PERIOD", "UNUSED HERE" },
    /* PG_MIX        */ { "LEVEL", "MUTE", "SOLO", "CHANNEL" },
    /* PG_ENV        */ { "@ENV1", "@ENV2", "@ENV3", "UNUSED HERE" },
    /* PG_LFO        */ { "DEPTH", "RATE", "WAVEFORM", "EFFECT" },
    /* PG_FX         */ { "EFFECT", "STEP", "PATTERN", "NOTE" },
    /* PG_ARP        */ { "SEMI 1", "SEMI 2", "SEMI 3", "EFFECT" },
    /* PG_GLOBAL     */ { "TEMPO", "STEPS/BAR", "ROOT", "MODE" },
};

/* Song builder (structured song): the grid is moved by CURSOR (section, X) and
 * PAGE (role, Y), so all four knobs edit values (feature 013). */
static const char *const k_song_knobs_structured[4] = {
    "PATTERN", "INSTRUMENT", "TEMPO", "FORM"
};

/* The Song page's two shapes. `structured` = the section/form builder. */
static const char *song_cursor_label(int structured) { return structured ? "SECTION" : "CHANNEL"; }
static const char *song_page_label(int structured) { return structured ? "ROLE" : NULL; }
static const char *song_select_label(int structured) { return structured ? "OPEN PATTERN / ADD (+)" : "MAKE SECTIONAL"; }
static const char *song_edit_label(int structured) { return structured ? "PATTERN (+K1) / RENAME (+CURSOR)" : NULL; }

/* The Sequence page's two shapes (feature 015). On a structured song the lane is
 * the current section's role part, so the tile's pattern is the only value: a
 * part carries no per-tile octave and is not bound to a sequence by hand. The
 * classic map's `OCTAVE` / `BIND SEQ` are refused on that shape, so the panel
 * must not advertise them. */
static const char *const k_seq_knobs_structured[4] = {
    "PATTERN", "UNUSED HERE", "UNUSED HERE", "UNUSED HERE"
};

/* NULL = the control has no meaning on that page. */
static const char *const k_cursor[PG_COUNT] = {
    "CHANNEL", "TILE (EDIT: MOVE)", "STEP", "INSTRUMENT", "CHANNEL",
    "WAVE SAMPLE (WAVE)", "EFFECT", "STEP", "EFFECT", NULL
};
static const char *const k_page[PG_COUNT] = {
    NULL, "CHANNEL", "PAGE OF 16 STEPS", "PAGE OF 8 INSTRUMENTS", NULL,
    "PAGE OF 16 SAMPLES", NULL, "PAGE OF 16 STEPS", NULL, NULL
};
static const char *const k_select[PG_COUNT] = {
    "MAKE SECTIONAL", "ADD TILE", "CLEAR STEP", "USE FOR CHANNEL", "MUTE (EDIT: SOLO)",
    "WAVE LIST", "NEW VIBRATO", "APPLY EFFECT", "NEW ARPEGGIO", "NEW SONG"
};
static const char *const k_edit[PG_COUNT] = {
    "PATTERN / APPEND (+K3)", "REMOVE (+SELECT); MOVE (+CURSOR)", "HOLD (+SELECT); STAY (+KEY)", NULL, "SOLO (+SELECT)",
    NULL, NULL, NULL, NULL, NULL
};

const char *ctl_knob_label(page_t page, int k, const ctl_ctx_t *ctx) {
    static const ctl_ctx_t dflt = { 0, 0, 0 };
    if (!ctx) ctx = &dflt;
    if ((unsigned)page >= (unsigned)PG_COUNT || k < 0 || k > 3) return "?";
    int voice = ctx->voice;
    const char *s = k_knobs[page][k];
    if (page == PG_SONG && ctx->structured) s = k_song_knobs_structured[k];
    else if (page == PG_SEQUENCE && ctx->structured) s = k_seq_knobs_structured[k];
    if (page == PG_ENV && ctx->sweep_view && voice == BAX_VOICE_PULSE1) {
        static const char *const sw[4] = { "TIME", "MODE", "SHIFT", "UNUSED HERE" };
        return sw[k];
    }
    if (s[0] != '@') {
        if (page == PG_INSTRUMENT && voice == BAX_VOICE_WAVE) {
            static const char *const wave[4] = { "SAMPLE", "WAVE VOL", "PRESET", "UNUSED HERE" };
            return wave[k];
        }
        if (page == PG_INSTRUMENT && voice == BAX_VOICE_NOISE && k == 3) return "LENGTH";
        return s;
    }
    if (strcmp(s, "@PRIMARY") == 0) {
        if (voice == BAX_VOICE_WAVE) return "SAMPLE";
        if (voice == BAX_VOICE_NOISE) return "WIDTH";
        return "DUTY";
    }
    if (voice == BAX_VOICE_WAVE) {
        /* PG_ENV on a wave instrument is the wave drawing page. */
        static const char *const wave[3] = { "SAMPLE", "WAVE VOL", "PRESET" };
        return wave[s[4] - '1'];
    }
    static const char *const env[3] = { "LEVEL", "DIRECTION", "PERIOD" };
    return env[s[4] - '1'];
}

ctl_job_t ctl_job(page_t page, ctl_control_t c, const ctl_ctx_t *ctx) {
    static const ctl_ctx_t dflt = { 0, 0, 0 };
    if (!ctx) ctx = &dflt;
    const int structured = ctx->structured;
    ctl_job_t j = { "UNUSED HERE", 1 };
    if ((unsigned)page >= (unsigned)PG_COUNT) return j;
    const char *s = NULL;
    switch (c.kind) {
        case CTL_BUTTON:
            switch ((ctl_button_t)c.index) {
                case BTN_SEQ: s = "NEXT SCREEN"; break;
                case BTN_HOME: s = "BACK (HOLD: HELP)"; break;
                case BTN_SELECT:
                    if (page == PG_ENV) {
                        if (ctx->voice == BAX_VOICE_WAVE) s = "WAVE LIST";
                        else if (ctx->voice == BAX_VOICE_PULSE1)
                            s = ctx->sweep_view ? "ENVELOPE" : "SWEEP";
                        else s = "DONE (BACK)";
                    } else {
                        s = (page == PG_SONG) ? song_select_label(structured) : k_select[page];
                    }
                    break;
                case BTN_ENV: s = "ENVELOPE PAGE"; break;
                case BTN_LFO: s = "VIBRATO PAGE"; break;
                case BTN_FX: s = "EFFECT PICKER"; break;
                case BTN_ARP: s = "ARPEGGIO PAGE"; break;
                case BTN_GLO: s = "SONG SETTINGS PAGE"; break;
                case BTN_OCT_DOWN: s = "OCTAVE DOWN"; break;
                case BTN_OCT_UP: s = "OCTAVE UP"; break;
                case BTN_EDIT:
                    if (page == PG_INSTRUMENT)
                        s = "NEW (+SEL) RENAME (+K3) DELETE (+K4)";
                    else
                        s = (page == PG_SONG) ? song_edit_label(structured) : k_edit[page];
                    break;
                case BTN_PLAY: s = "PLAY / STOP"; break;
                case BTN_REC: s = "REC (NOT YET: 007)"; break;
                case BTN_SAVE: s = "SAVE (NOT YET: 006)"; break;
                default: break;
            }
            break;
        case CTL_ENCODER:
            if (c.index <= ENC_K4) {
                s = ctl_knob_label(page, c.index, ctx);
                /* A knob whose label is "UNUSED HERE" has no job: report it as
                   unused so the gate shows the reason instead of dispatching. */
                if (s && strcmp(s, "UNUSED HERE") == 0) s = NULL;
            } else if (c.index == ENC_CURSOR) {
                s = (page == PG_SONG) ? song_cursor_label(structured) : k_cursor[page];
                if (page == PG_ENV && ctx->voice != BAX_VOICE_WAVE) s = NULL;
                else if (page == PG_ENV) s = "WAVE SAMPLE";
            } else if (c.index == ENC_PAGE) {
                s = (page == PG_SONG) ? song_page_label(structured) : k_page[page];
                if (page == PG_ENV && ctx->voice != BAX_VOICE_WAVE) s = NULL;
                else if (page == PG_ENV) s = "PAGE OF 16 SAMPLES";
            } else if (c.index == ENC_FINE) {
                s = "FINE / COARSE STEP";
            }
            break;
        case CTL_NOTE_KEY:
            s = page == PG_PATTERN ? "ENTER NOTE + AUDITION" : "AUDITION";
            break;
        case CTL_MASTER:
            s = "OUTPUT LEVEL";
            break;
        default:
            break;
    }
    if (s) {
        j.label = s;
        j.unused = 0;
    }
    return j;
}

void ctl_unused_text(page_t page, ctl_control_t control, const ctl_ctx_t *ctx,
                     char *buf, int cap) {
    ctl_job_t j = ctl_job(page, control, ctx);
    bax_snprintf(buf, (size_t)cap, "%s: %s", ctl_control_name(control), j.label);
}
