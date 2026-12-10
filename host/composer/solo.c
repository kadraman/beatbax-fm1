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

#include "solo.h"

#include <string.h>

static void copy_name(char *dst, size_t cap, const char *src) {
    size_t i = 0;
    while (src && i + 1 < cap && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

int solo_song_build(const bax_song_t *song, size_t pattern, int channel,
                    const char *inst_name, solo_song_t *out) {
    int ch;
    if (!song || !out) return 0;
    if (pattern >= song->pattern_count) return 0;
    if (channel < 0 || channel >= BAX_MAX_CHANNELS) return 0;

    memset(out, 0, sizeof(*out));
    out->view = *song; /* shallow: patterns, instruments and effects are shared */

    /* The view plays a channel, not a form: drop the structured routing so the
       engine resolves the synthetic sequence directly. */
    out->view.channel_auto_form = false;
    out->view.auto_form_name[0] = '\0';
    out->view.auto_form_inst[0] = '\0';
    out->view.section_count = 0;
    out->view.sections = (bax_section_t *)0;
    out->view.form_count = 0;
    out->view.forms = (bax_form_t *)0;
    out->view.sequence_count = 1;
    out->view.sequences = &out->seq;

    copy_name(out->seq_name, sizeof(out->seq_name), "solo");
    copy_name(out->seq.name, sizeof(out->seq.name), out->seq_name);
    out->seq.items = &out->item;
    out->seq.item_count = 1;
    out->seq.item_capacity = 1;

    copy_name(out->item.pattern_name, sizeof(out->item.pattern_name), song->patterns[pattern].name);
    out->item.inst_override[0] = '\0';
    out->item.effect[0] = '\0';
    out->item.raw[0] = '\0';
    out->item.oct_offset = 0;
    out->item.vol_override = -1;

    out->refs[0] = out->seq.name;

    for (ch = 0; ch < BAX_MAX_CHANNELS; ch++) {
        bax_channel_t *target = &out->view.channels[ch];
        /* `ref_names` points into the real song's heap: never alias it here. */
        target->ref_names = (char **)0;
        target->ref_count = 0;
        target->ref_is_pat = false;
        target->role[0] = '\0';     /* role bindings need sections */
        target->form_ref[0] = '\0';
        if (ch != channel) continue;
        target->ref_names = out->refs;
        target->ref_count = 1;
        if (target->default_inst[0] == '\0' && inst_name && inst_name[0])
            copy_name(target->default_inst, sizeof(target->default_inst), inst_name);
    }
    return 1;
}
