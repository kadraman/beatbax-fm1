/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 BeatBax FM-1 contributors
 *
 * Feature 005 (T004): panel graphics for the composer.
 *
 * The screens are drawn into a grid of character cells (host/composer/grid.h).
 * This module owns the ST7789 panel: it initialises it, remembers what the
 * panel currently shows, and sends only the cells that changed, one panel
 * window per run of changed cells. It replaces the 2x2-rectangle glyphs of
 * player.c (30 panel transfers per character) with one window per run.
 *
 * Main loop only. Never call from the audio callback (the panel transfer waits
 * on SPI) and never while a flash erase is in progress.
 */
#ifndef BB_UI_GFX_H
#define BB_UI_GFX_H

#include <stdint.h>

#include "grid.h"
#include "canvas.h"

/* Bring up the panel (does not turn the backlight on) and clear it to black. */
void gfx_init(void);

/* Send every cell of `want` that differs from what the panel shows. Returns the
 * number of cells sent. */
int gfx_present(const grid_t *want);

/* Forget what the panel shows: the next gfx_present sends every cell. */
void gfx_invalidate(void);

/* Fill the whole panel with a palette colour (GC_*); also invalidates. */
void gfx_fill(uint8_t palette_index);

/* Solid rectangle in RGB565 (boot stage marks, OTA progress, fault screen). It paints
 * outside the cell grid's knowledge, so it invalidates: the next gfx_present resends all. */
void gfx_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t rgb565);

/* Present the pixel canvas (feature 005 D9): send every dirty rectangle and
 * clear the dirty list. Returns the number of pixels sent. Main loop only. */
int gfx_present_canvas(canvas_t *cv);

#endif /* BB_UI_GFX_H */
