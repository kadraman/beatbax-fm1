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

/* Streaming peak-limit scale (feature 009). See gb_peak.h. */

#include "bax_libc.h"
#include "gb_peak.h"

int32_t gb_peak_scale_from_abs(int64_t peak) {
    if (peak > GB_PEAK_CEILING) {
        /* bax_udivmod64: no __udivdi3 from flash on the device (see bax_libc.h). */
        return (int32_t)bax_udivmod64((uint64_t)GB_PEAK_CEILING << 15, (uint64_t)peak, NULL);
    }
    return 0;
}

int32_t gb_peak_scale_q15(const gb_song_blob_t *blob) {
    return gb_peak_scale_from_abs(gb_stream_peak_abs(blob));
}
