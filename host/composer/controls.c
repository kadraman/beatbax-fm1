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
 * D2: the raw-id table. Only OCT- (0), OCT+ (1) and PLAY (12) are identified.
 * Filling in the other ids is hardware task T034: press each button on a real
 * FM-1 with the diagnostic screen and record its id here. Until then those
 * ids produce an on-screen "not mapped yet" response, never silence.
 */
const int8_t ctl_raw_button_map[CTL_RAW_BUTTONS] = {
    /* 0 */ BTN_OCT_DOWN,
    /* 1 */ BTN_OCT_UP,
    /* 2 */ BTN_NONE,
    /* 3 */ BTN_NONE,
    /* 4 */ BTN_NONE,
    /* 5 */ BTN_NONE,
    /* 6 */ BTN_NONE,
    /* 7 */ BTN_NONE,
    /* 8 */ BTN_NONE,
    /* 9 */ BTN_NONE,
    /* 10 */ BTN_NONE,
    /* 11 */ BTN_NONE,
    /* 12 */ BTN_PLAY,
    /* 13 */ BTN_NONE,
};

ctl_button_t ctl_button_from_raw(int raw_id) {
    if (raw_id < 0 || raw_id >= CTL_RAW_BUTTONS) return BTN_NONE;
    return (ctl_button_t)ctl_raw_button_map[raw_id];
}

static const char *const k_button_names[BTN_COUNT] = {
    "SEQ", "HOME", "PRESETS", "SELECT", "ALGORITHM", "ENV", "LFO", "FX", "ARP", "SCL", "GLO",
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

/* K1-K4 labels. Voice-dependent ones are patched in ctl_knob_label(). */
static const char *const k_knobs[PG_COUNT][4] = {
    /* PG_SONG       */ { "TEMPO", "STEPS/BAR", "CHANNEL", "INSTRUMENT" },
    /* PG_PATTERN    */ { "NOTE", "LENGTH", "PATTERN", "EFFECT" },
    /* PG_CHAIN      */ { "PATTERN", "OCTAVE", "SEQUENCE", "CHANNEL" },
    /* PG_INSTRUMENT */ { "@PRIMARY", "VOLUME", "INSTRUMENT", "LENGTH" },
    /* PG_MIX        */ { "LEVEL", "MUTE", "SOLO", "CHANNEL" },
    /* PG_INST_LIST  */ { "INSTRUMENT", "@PRIMARY", "VOLUME", "CHANNEL" },
    /* PG_ENV        */ { "@ENV1", "@ENV2", "@ENV3", "INSTRUMENT" },
    /* PG_LFO        */ { "DEPTH", "RATE", "WAVEFORM", "EFFECT" },
    /* PG_FX         */ { "EFFECT", "STEP", "PATTERN", "NOTE" },
    /* PG_ARP        */ { "SEMI 1", "SEMI 2", "SEMI 3", "EFFECT" },
    /* PG_SCALE      */ { "ROOT", "MODE", "TEMPO", "STEPS/BAR" },
    /* PG_GLOBAL     */ { "TEMPO", "STEPS/BAR", "ROOT", "MODE" },
};

/* NULL = the control has no meaning on that page. */
static const char *const k_cursor[PG_COUNT] = {
    "CHANNEL", "STEP", "TILE (EDIT: MOVE)", "INSTRUMENT", "CHANNEL",
    "HIGHLIGHT", "WAVE SAMPLE (WAVE)", "EFFECT", "STEP", "EFFECT", NULL, NULL
};
static const char *const k_page[PG_COUNT] = {
    NULL, "PAGE OF 16 STEPS", "PAGE OF 8 TILES", NULL, NULL,
    NULL, NULL, NULL, "PAGE OF 16 STEPS", NULL, NULL, NULL
};
static const char *const k_select[PG_COUNT] = {
    "OPEN CHANNEL IN PATTERN", "CLEAR STEP", "ADD TILE", "USE FOR CHANNEL", "MUTE (EDIT: SOLO)",
    "USE FOR CHANNEL", "NEXT WAVE PRESET (WAVE)", "NEW VIBRATO", "APPLY EFFECT", "NEW ARPEGGIO",
    "SCALE ON / OFF", NULL
};
static const char *const k_edit[PG_COUNT] = {
    NULL, "HOLD (+SELECT); STAY (+KEY)", "REMOVE (+SELECT); MOVE (+CURSOR)", NULL, "SOLO (+SELECT)",
    NULL, NULL, NULL, NULL, NULL, NULL, NULL
};

const char *ctl_knob_label(page_t page, int k, int voice) {
    if ((unsigned)page >= (unsigned)PG_COUNT || k < 0 || k > 3) return "?";
    const char *s = k_knobs[page][k];
    if (s[0] != '@') return s;
    if (strcmp(s, "@PRIMARY") == 0) {
        if (voice == BAX_VOICE_WAVE) return "WAVE VOL";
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

ctl_job_t ctl_job(page_t page, ctl_control_t c) {
    ctl_job_t j = { "UNUSED HERE", 1 };
    if ((unsigned)page >= (unsigned)PG_COUNT) return j;
    const char *s = NULL;
    switch (c.kind) {
        case CTL_BUTTON:
            switch ((ctl_button_t)c.index) {
                case BTN_SEQ: s = "NEXT SCREEN"; break;
                case BTN_HOME: s = "BACK (HOLD: HELP)"; break;
                case BTN_PRESETS: s = "INSTRUMENT LIST"; break;
                case BTN_SELECT: s = k_select[page]; break;
                case BTN_ALGORITHM: j.label = "UNUSED ON GAME BOY"; return j;
                case BTN_ENV: s = "ENVELOPE PAGE"; break;
                case BTN_LFO: s = "VIBRATO PAGE"; break;
                case BTN_FX: s = "EFFECT PICKER"; break;
                case BTN_ARP: s = "ARPEGGIO PAGE"; break;
                case BTN_SCL: s = "SCALE PAGE"; break;
                case BTN_GLO: s = "SONG SETTINGS PAGE"; break;
                case BTN_OCT_DOWN: s = "OCTAVE DOWN"; break;
                case BTN_OCT_UP: s = "OCTAVE UP"; break;
                case BTN_EDIT: s = k_edit[page]; break;
                case BTN_PLAY: s = "PLAY / STOP"; break;
                case BTN_REC: s = "REC (NOT YET: 007)"; break;
                case BTN_SAVE: s = "SAVE (NOT YET: 006)"; break;
                default: break;
            }
            break;
        case CTL_ENCODER:
            if (c.index <= ENC_K4) {
                s = ctl_knob_label(page, c.index, BAX_VOICE_PULSE1);
            } else if (c.index == ENC_CURSOR) {
                s = k_cursor[page];
            } else if (c.index == ENC_PAGE) {
                s = k_page[page];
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

void ctl_unused_text(page_t page, ctl_control_t control, char *buf, int cap) {
    ctl_job_t j = ctl_job(page, control);
    if (control.kind == CTL_BUTTON && control.index == BTN_ALGORITHM) {
        bax_snprintf(buf, (size_t)cap, "ALGORITHM: UNUSED ON GAME BOY");
    } else {
        bax_snprintf(buf, (size_t)cap, "%s: %s", ctl_control_name(control), j.label);
    }
}
