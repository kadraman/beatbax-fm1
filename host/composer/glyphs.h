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
 * Cell glyphs (feature 005, T004): which pixels of a 10 x 12 cell are lit for a
 * character. Text is a 3x5 font drawn at 2x (a 6x10 glyph centred in the cell);
 * the graphic cells (GCH_*) are small shapes. Portable so the host tests can
 * check that every character a screen emits has a glyph; the firmware's gfx.c
 * only maps lit/unlit to the palette.
 */

#ifndef BAX_COMPOSER_GLYPHS_H
#define BAX_COMPOSER_GLYPHS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Is pixel (px 0..9, py 0..11) of the cell lit for character `ch`? */
int glyph_pixel(uint8_t ch, int px, int py);

/* 1 if the character draws something (or is the space), 0 if it would be a blank gap. */
int glyph_defined(uint8_t ch);

#ifdef __cplusplus
}
#endif

#endif /* BAX_COMPOSER_GLYPHS_H */
