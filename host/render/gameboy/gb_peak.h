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
 * Streaming peak-limit scale (feature 009).
 *
 * The offline renderer computes the BeatBax 0.95 peak ceiling from a whole-song
 * int32 mix buffer, which would not fit in device RAM. The device computes the
 * identical Q15 scale by streaming the compiled blob through the real-time mixer
 * and tracking the maximum absolute sample. The result equals
 * gb_song_peak_scale_q15() exactly (tested on every fixture and on a synthetic
 * loud song).
 */

#ifndef BAX_GB_PEAK_H
#define BAX_GB_PEAK_H

#include "gb_stream.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 0.95 of full scale in Q15 (PLAYBACK_PEAK_CEILING), expressed in sample units. */
#define GB_PEAK_CEILING 31130

/* Q15 scale for a given unscaled peak magnitude: 0 (= no scaling) when the mix
 * stays under the ceiling, else (ceiling << 15) / peak. */
int32_t gb_peak_scale_from_abs(int64_t peak);

/* Streaming analysis of a validated blob. The blob's own `scale` is ignored. */
int32_t gb_peak_scale_q15(const gb_song_blob_t *blob);

#ifdef __cplusplus
}
#endif

#endif /* BAX_GB_PEAK_H */
