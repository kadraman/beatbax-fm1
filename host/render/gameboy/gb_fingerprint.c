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

/* Engine output fingerprints (feature 009). See gb_fingerprint.h. */

#include "gb_fingerprint.h"

typedef struct {
    uint32_t h;
} fnv_t;

static void fnv_init(fnv_t *f) { f->h = 2166136261u; }

static void fnv_byte(fnv_t *f, uint8_t b) {
    f->h ^= b;
    f->h *= 16777619u;
}

static void fnv_u32(fnv_t *f, uint32_t v) {
    for (int i = 0; i < 4; i++) {
        fnv_byte(f, (uint8_t)(v >> (8 * i)));
    }
}

static void fnv_i32(fnv_t *f, int32_t v) { fnv_u32(f, (uint32_t)v); }

static void fnv_str(fnv_t *f, const char *s) {
    while (*s) {
        fnv_byte(f, (uint8_t)*s++);
    }
    fnv_byte(f, 0);
}

uint32_t gb_fingerprint_text(const char *s, size_t n) {
    fnv_t f;
    fnv_init(&f);
    for (size_t i = 0; i < n; i++) {
        fnv_byte(&f, (uint8_t)s[i]);
    }
    return f.h;
}

uint32_t gb_fingerprint_blob(const gb_song_blob_t *b) {
    fnv_t f;
    fnv_init(&f);
    fnv_u32(&f, b->magic);
    fnv_u32(&f, b->version);
    fnv_u32(&f, b->sample_rate);
    fnv_u32(&f, b->total_frames);
    fnv_u32(&f, b->scale);
    fnv_u32(&f, b->bpm);
    fnv_str(&f, b->name);
    fnv_u32(&f, b->inst_count);
    for (uint16_t i = 0; i < b->inst_count; i++) {
        const gb_song_inst_t *s = &b->insts[i];
        fnv_u32(&f, s->voice);
        fnv_u32(&f, s->duty_x10);
        fnv_u32(&f, s->env_initial);
        fnv_u32(&f, s->env_period);
        fnv_u32(&f, s->env_dir);
        fnv_u32(&f, s->sweep_present);
        fnv_u32(&f, s->sweep_time);
        fnv_u32(&f, s->sweep_dir);
        fnv_u32(&f, s->sweep_shift);
        for (int k = 0; k < 32; k++) {
            fnv_u32(&f, s->wave_table[k]);
        }
        fnv_i32(&f, s->wave_sum);
        fnv_u32(&f, s->wave_volume);
        fnv_u32(&f, s->noise_width);
        fnv_i32(&f, s->noise_note_index);
        fnv_u32(&f, s->noise_shift);
        fnv_u32(&f, s->noise_divisor);
        fnv_u32(&f, s->prog.enabled ? 1u : 0u);
        if (s->prog.enabled) {
            fnv_i32(&f, s->prog.count);
            fnv_i32(&f, s->prog.loop_to);
            for (int k = 0; k < s->prog.count; k++) {
                fnv_i32(&f, s->prog.rows[k].offset);
                fnv_i32(&f, s->prog.rows[k].vol);
                fnv_i32(&f, s->prog.rows[k].duty);
            }
        }
    }
    fnv_u32(&f, b->fx_count);
    for (uint16_t i = 0; i < b->fx_count; i++) {
        const gb_song_fx_t *x = &b->fxs[i];
        fnv_i32(&f, x->vib_depth);
        fnv_i32(&f, x->vib_rate);
        fnv_u32(&f, x->vib_waveform);
        fnv_i32(&f, x->vib_duration_ms);
        fnv_i32(&f, x->vib_delay_ms);
        for (int k = 0; k < 4; k++) {
            fnv_i32(&f, x->arp_semis[k]);
        }
        fnv_i32(&f, x->arp_count);
        fnv_i32(&f, x->port_speed);
        fnv_i32(&f, x->bend_semi_q16);
        fnv_i32(&f, x->bend_delay_ms);
        fnv_i32(&f, x->bend_time_ms);
        fnv_str(&f, x->bend_curve);
    }
    fnv_u32(&f, b->event_count);
    for (uint32_t i = 0; i < b->event_count; i++) {
        const gb_song_event_t *e = &b->events[i];
        fnv_u32(&f, e->start);
        fnv_u32(&f, e->len);
        fnv_i32(&f, e->midi);
        fnv_u32(&f, e->inst);
        fnv_u32(&f, e->fx);
        fnv_u32(&f, e->channel);
        fnv_u32(&f, e->join);
        fnv_u32(&f, e->hold);
        fnv_i32(&f, e->vol_override);
    }
    return f.h;
}
