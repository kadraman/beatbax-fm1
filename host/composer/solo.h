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
 * One-pattern audition view (feature 012).
 *
 * "PLAY on the Pattern screen" compiles and plays just the pattern on screen. The
 * engine compiles a song model, so the view is a shallow copy of the song whose
 * chosen channel plays a synthetic one-item sequence holding that pattern: no
 * pattern, instrument or effect data is duplicated, and nothing in the real model
 * is modified. Everything here is plain model surgery, so it runs on the host
 * tests as well as on the device.
 */

#ifndef BAX_COMPOSER_SOLO_H
#define BAX_COMPOSER_SOLO_H

#include <stddef.h>

#include "song_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Storage for the view. Keep it in RAM; it points into the song it was built
 * from and must not outlive it. */
typedef struct {
    bax_song_t view;                    /* the model handed to the engine */
    bax_sequence_t seq;                 /* the synthetic one-item sequence */
    bax_seq_item_t item;                /* ... and its single item */
    char *refs[1];                      /* the channel's reference list */
    char seq_name[BAX_MAX_NAME_LEN];
} solo_song_t;

/* Build a view of `song` that plays only `pattern` on `channel`. `inst_name`
 * (may be "" or NULL) becomes the channel instrument when the channel has none,
 * so an audition is never silent. Returns 1 on success, 0 when the pattern or
 * channel does not exist. */
int solo_song_build(const bax_song_t *song, size_t pattern, int channel,
                    const char *inst_name, solo_song_t *out);

#ifdef __cplusplus
}
#endif

#endif /* BAX_COMPOSER_SOLO_H */
