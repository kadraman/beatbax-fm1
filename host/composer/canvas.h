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
 * Portable pixel canvas (feature 005, D9).
 *
 * A 240 × 240 RGB565 framebuffer with draw primitives and dirty-rect tracking.
 * Portable C: no LCD, no Felucca, no allocation beyond the caller-provided
 * pixel buffer. Host-tested: a software rasterizer dumps the canvas to PPM.
 *
 * The framebuffer is owned by the caller. On the firmware it lives in .bss
 * (115 KB, within the 432 KB RAM region from feature 010). The canvas tracks
 * which rectangles have been drawn to (dirty rects); the firmware blits those
 * rects over SPI+DMA using the existing fm1_lcd_hw.h window commands.
 *
 * Text uses a 3x5 font at 2x (6 x 10 px glyph). A larger 5x7 font at 2x
 * (10 x 14 px) is available for headers. Lower case is folded to upper.
 */

#ifndef BAX_COMPOSER_CANVAS_H
#define BAX_COMPOSER_CANVAS_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CANVAS_W 240
#define CANVAS_H 240

/* RGB565 convenience: (r,g,b) each 0..255 */
#define CANVAS_RGB565(r, g, b) \
    ((uint16_t)((((uint16_t)((r) & 0xF8) << 8) | ((uint16_t)((g) & 0xFC) << 3) | ((uint16_t)(b) >> 3))))

/* Predefined palette colours (RGB565 values live in canvas_palette[]). */
typedef enum {
    C_BLACK = 0,
    C_WHITE,
    C_DIM,      /* dark grey: separators, unused text */
    C_GREY,     /* mid grey: secondary text */
    C_BLUE,     /* title bar background */
    C_CYAN,     /* values / accents */
    C_GREEN,    /* playing / audible */
    C_YELLOW,   /* cursor, toast */
    C_ORANGE,   /* edit-held / warnings */
    C_RED,      /* muted / errors */
    C_MAGENTA,
    C_CH1,      /* channel 1 blue   #2f7cd6 */
    C_CH2,      /* channel 2 cyan   #56cfe1 */
    C_CH3,      /* channel 3 teal   #4ec9b0 */
    C_CH4,      /* channel 4 orange #e0a24e */
    C_ACCENT,   /* accent yellow    #f5d76e */
    C_COUNT
} canvas_colour_t;

/* RGB565 values for the predefined palette. Indexed by canvas_colour_t. */
extern const uint16_t canvas_palette[C_COUNT];

/* Dirty rectangle. */
typedef struct {
    int16_t x, y, w, h;
} canvas_rect_t;

#define CANVAS_MAX_DIRTY 128

/* The canvas. pixels[CANVAS_H][CANVAS_W] is a flat array of CANVAS_W * CANVAS_H uint16_t values.
   The struct stores a pointer so the caller (firmware .bss or host heap) owns the memory. */
typedef struct {
    uint16_t *pixels;           /* CANVAS_W * CANVAS_H entries, row-major */
    canvas_rect_t dirty[CANVAS_MAX_DIRTY];
    int dirty_count;
} canvas_t;

/* Initialise a canvas: fill with `bg`, clear dirty list. `pixels` must point
   to at least CANVAS_W * CANVAS_H uint16_t values (115 KB on most platforms). */
void canvas_init(canvas_t *c, uint16_t *pixels, uint16_t bg);

/* Fill the entire canvas with `rgb`. Clears and sets one dirty rect covering
   the whole canvas. */
void canvas_clear(canvas_t *c, uint16_t rgb);

/* ---- Primitives ---- */

/* Fill a rectangle with `rgb`. Clipped to the canvas. */
void canvas_fill_rect(canvas_t *c, int x, int y, int w, int h, uint16_t rgb);

/* Fill a rectangle using a palette colour. */
void canvas_fill_rect_c(canvas_t *c, int x, int y, int w, int h, canvas_colour_t col);

/* Outline a rectangle (1 px border on the inside edge). */
void canvas_stroke_rect(canvas_t *c, int x, int y, int w, int h, uint16_t rgb);

/* Rounded rectangle (filled). `r` is the corner radius in pixels. */
void canvas_round_rect(canvas_t *c, int x, int y, int w, int h, int r, uint16_t rgb);

/* Horizontal bar showing `value / max` filled from the left.  `fg` is the
   filled portion, `bg` is the unfilled track. */
void canvas_hbar(canvas_t *c, int x, int y, int w, int h, int value, int max,
                 uint16_t fg, uint16_t bg);

/* Vertical bar (fader) showing `value / max` filled from the bottom. */
void canvas_vbar(canvas_t *c, int x, int y, int w, int h, int value, int max,
                 uint16_t fg, uint16_t bg);

/* Polyline: connect (points[i], points[i+1]) for i = 0, 2, 4, ... n-2
   with 1 px lines in `rgb`. n must be even and >= 2. */
void canvas_polyline(canvas_t *c, int n, const int16_t *points, uint16_t rgb);

/* Text at default scale (3×5 font at 2×, 6 × 10 px per character).
   Returns the x position after the last character. */
int canvas_text(canvas_t *c, int x, int y, const char *text, uint16_t rgb);

/* Text at small scale (3×5 font at 1×, 3 × 5 px per character, 4 px pitch).
   For dense tile labels. Returns the x position after the last character. */
int canvas_text_small(canvas_t *c, int x, int y, const char *text, uint16_t rgb);

/* Text at header scale (5×7 font at 2×, 10 × 14 px glyph, 12 px pitch). This is
   the readable graph-title font used by the Instrument/ENV pages. Returns the x
   position after the last character. */
int canvas_text_header(canvas_t *c, int x, int y, const char *text, uint16_t rgb);

/* 5×7 font at 1× (5 × 7 px glyph, 6 px pitch): a legible one-line hint that
   stays narrower than canvas_text_header(). */
int canvas_text_header_small(canvas_t *c, int x, int y, const char *text, uint16_t rgb);

/* ---- Dirty-rect management ---- */

/* Clear the dirty list (call after flushing to the panel). */
void canvas_clear_dirty(canvas_t *c);

/* Number of dirty rectangles. */
int canvas_dirty_count(const canvas_t *c);

/* Pointer to the i-th dirty rectangle (0 <= i < dirty_count). */
const canvas_rect_t *canvas_dirty_rect(const canvas_t *c, int i);

/* Merge all dirty rects into a single bounding rect. Returns {0,0,0,0} if
   none are dirty. */
canvas_rect_t canvas_dirty_bounds(const canvas_t *c);

/* ---- Software rasterizer (host parity) ---- */

/* Write the canvas as a plain PPM (P6) to `buf`, which must be at least
   `canvas_ppm_size()` bytes. Returns bytes written. */
size_t canvas_ppm_size(void);
size_t canvas_ppm_write(const canvas_t *c, char *buf);

#ifdef __cplusplus
}
#endif

#endif /* BAX_COMPOSER_CANVAS_H */