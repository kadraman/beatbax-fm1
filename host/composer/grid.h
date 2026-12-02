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
 * Character-cell screen model (feature 005, T004).
 *
 * The FM-1 has a 240x240 RGB565 panel and 96 KiB of RAM, so a full frame
 * (115 KB) does not fit. Screens are therefore drawn into a small grid of
 * character cells (24 x 20 cells of 10 x 12 px, 2 bytes each), and only the
 * cells that differ from what the panel already shows are sent. That is the
 * dirty-rectangle list: grid_flush() reports runs of changed cells in one row,
 * each run is one panel window and one DMA transfer.
 *
 * Everything here is portable and host-tested. The firmware supplies only the
 * glyph renderer and the panel transfer (firmware/app/ui/gfx.c). Nothing here
 * may be called from the audio callback.
 *
 * Text is upper case; lower case input is folded. Cells use an attribute byte
 * (low nibble foreground colour, high nibble background colour). Besides ASCII
 * there are a few graphic cells (bars, blocks, a play marker) above 0x7F.
 */

#ifndef BAX_COMPOSER_GRID_H
#define BAX_COMPOSER_GRID_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GRID_COLS 24
#define GRID_ROWS 20
#define GRID_CELL_W 10
#define GRID_CELL_H 12

/* Palette indices (the firmware maps them to RGB565). */
enum {
    GC_BLACK = 0,
    GC_WHITE,
    GC_DIM,    /* dark grey: separators, unused text */
    GC_GREY,   /* mid grey: secondary text */
    GC_BLUE,   /* title bar */
    GC_CYAN,   /* values */
    GC_GREEN,  /* playing / audible */
    GC_YELLOW, /* cursor, toast */
    GC_ORANGE, /* edit-held / warnings */
    GC_RED,    /* muted / errors */
    GC_MAGENTA,
    GC_COUNT
};

#define GRID_ATTR(fg, bg) ((uint8_t)(((bg) << 4) | (fg)))
#define GRID_FG(attr) ((attr) & 0x0F)
#define GRID_BG(attr) (((attr) >> 4) & 0x0F)
/* The same colours, swapped (cursor / selected). */
#define GRID_INVERT(attr) GRID_ATTR(GRID_BG(attr), GRID_FG(attr))

/* Graphic cells. 0x80..0x87 are vertical bars filling 1..8 eighths of the cell
 * from the bottom. */
enum {
    GCH_BAR1 = 0x80,
    GCH_BAR8 = 0x87,
    GCH_FULL = 0x88,  /* solid cell */
    GCH_LHALF = 0x89, /* left half solid (horizontal bar end) */
    GCH_PLAY = 0x8A,  /* right-pointing triangle */
    GCH_UP = 0x8B,
    GCH_DOWN = 0x8C,
    GCH_DOT = 0x8D,   /* small filled square (a step with something in it) */
    GCH_SHADE = 0x8E, /* checker (empty bar track) */
    GCH_HOLD = 0x8F   /* continuation of a held note */
};

typedef struct {
    uint8_t ch;
    uint8_t attr;
} grid_cell_t;

typedef struct {
    grid_cell_t cell[GRID_ROWS][GRID_COLS];
} grid_t;

/* Fill every cell with a space in `attr`. */
void grid_clear(grid_t *g, uint8_t attr);

/* Set one cell; out-of-range coordinates are ignored. */
void grid_put(grid_t *g, int col, int row, uint8_t ch, uint8_t attr);

/* Text, clipped to the row; returns the column after the last cell written. */
int grid_text(grid_t *g, int col, int row, const char *text, uint8_t attr);

/* Text in at most `width` cells, padded with spaces (and truncated if longer). */
int grid_field(grid_t *g, int col, int row, int width, const char *text, uint8_t attr);

/* Right-aligned text ending at the cell before col + width. */
int grid_field_right(grid_t *g, int col, int row, int width, const char *text, uint8_t attr);

/* `n` copies of `ch` starting at (col, row). */
void grid_fill(grid_t *g, int col, int row, int n, uint8_t ch, uint8_t attr);

/* Signed decimal, right-aligned in `width` cells. */
void grid_int(grid_t *g, int col, int row, int width, int value, uint8_t attr);

/* Horizontal bar of `cells` cells showing value/max, in whole and half cells. */
void grid_hbar(grid_t *g, int col, int row, int cells, int value, int max, uint8_t fg, uint8_t bg);

/* Change the attribute of `n` cells without touching their characters. */
void grid_attr(grid_t *g, int col, int row, int n, uint8_t attr);

/* Number of cells that differ between two grids. */
int grid_diff_count(const grid_t *shown, const grid_t *want);

/* Receives one run of changed cells in a row. */
typedef void (*grid_run_fn)(void *ctx, int col, int row, const grid_cell_t *cells, int n);

/*
 * Calls `fn` for each run of changed cells (a run ends at an unchanged cell or
 * the end of the row), then copies `want` into `shown`. Returns the number of
 * cells sent. A run is never longer than GRID_COLS.
 */
int grid_flush(grid_t *shown, const grid_t *want, grid_run_fn fn, void *ctx);

/* Plain-text snapshot (graphic cells as '#'), rows separated by '\n'. buf >= GRID_COLS*GRID_ROWS + GRID_ROWS + 1. */
void grid_snapshot(const grid_t *g, char *buf);

#ifdef __cplusplus
}
#endif

#endif /* BAX_COMPOSER_GRID_H */
