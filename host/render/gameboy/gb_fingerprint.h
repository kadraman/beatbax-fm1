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
 * Deterministic fingerprints of engine output (feature 009).
 *
 * FNV-1a over canonical text and over every field of a compiled song blob, so
 * the host golden test (host/tests/engine) and the on-device self-test compare
 * the same 32-bit values. Integer-only; no allocation.
 */

#ifndef BAX_GB_FINGERPRINT_H
#define BAX_GB_FINGERPRINT_H

#include "gb_stream.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* FNV-1a 32-bit over `n` bytes of text (the canonical `.bax` output). */
uint32_t gb_fingerprint_text(const char *s, size_t n);

/* FNV-1a 32-bit over every field of the blob (header, instruments, effects, events). */
uint32_t gb_fingerprint_blob(const gb_song_blob_t *blob);

#ifdef __cplusplus
}
#endif

#endif /* BAX_GB_FINGERPRINT_H */
