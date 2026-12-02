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
 * Host-only file helpers around the song engine (feature 009).
 *
 * The engine core (song_model / song_parse / song_write / gb_*) has no stdio.
 * These wrappers read and write .bax files on a hosted OS and are NOT compiled
 * into the firmware.
 */

#ifndef BAX_SONG_IO_H
#define BAX_SONG_IO_H

#include "song_model.h"
#include "song_parse.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Parse a .bax file from `path` into a structured song model. */
bool bax_song_parse_file(const char *path, bax_song_t *out_song, bax_error_t *out_err);

/* Serialize `song` in canonical .bax format and write it to `path`. */
bool bax_song_write_file(const bax_song_t *song, const char *path);

#ifdef __cplusplus
}
#endif

#endif /* BAX_SONG_IO_H */
