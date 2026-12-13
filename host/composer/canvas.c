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

#include "canvas.h"
#include <string.h>
#ifndef BAX_FREESTANDING
#include <stdio.h>
#endif

/* ------------------------------------------------------------------ */
/* Palette                                                             */
/* ------------------------------------------------------------------ */

const uint16_t canvas_palette[C_COUNT] = {
    [C_BLACK]   = CANVAS_RGB565(0, 0, 0),
    [C_WHITE]   = CANVAS_RGB565(255, 255, 255),
    [C_DIM]     = CANVAS_RGB565(57, 57, 57),
    [C_GREY]    = CANVAS_RGB565(132, 132, 132),
    [C_BLUE]    = CANVAS_RGB565(0, 0, 255),
    [C_CYAN]    = CANVAS_RGB565(0, 255, 255),
    [C_GREEN]   = CANVAS_RGB565(0, 255, 0),
    [C_YELLOW]  = CANVAS_RGB565(255, 255, 0),
    [C_ORANGE]  = CANVAS_RGB565(253, 178, 32),
    [C_RED]     = CANVAS_RGB565(255, 0, 0),
    [C_MAGENTA] = CANVAS_RGB565(255, 0, 255),
    [C_CH1]     = CANVAS_RGB565(47, 124, 214),   /* #2f7cd6 */
    [C_CH2]     = CANVAS_RGB565(86, 207, 225),    /* #56cfe1 */
    [C_CH3]     = CANVAS_RGB565(78, 201, 176),    /* #4ec9b0 */
    [C_CH4]     = CANVAS_RGB565(224, 162, 78),    /* #e0a24e */
    [C_ACCENT]  = CANVAS_RGB565(245, 215, 110),   /* #f5d76e */
};

/* ------------------------------------------------------------------ */
/* Internal helpers                                                    */
/* ------------------------------------------------------------------ */

static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
static int iclamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void set_px(canvas_t *c, int x, int y, uint16_t rgb) {
    if (x < 0 || x >= CANVAS_W || y < 0 || y >= CANVAS_H) return;
    c->pixels[y * CANVAS_W + x] = rgb;
}

/* ------------------------------------------------------------------ */
/* Dirty-rect tracking                                                 */
/* ------------------------------------------------------------------ */

void canvas_clear_dirty(canvas_t *c) { c->dirty_count = 0; }
int canvas_dirty_count(const canvas_t *c) { return c->dirty_count; }

const canvas_rect_t *canvas_dirty_rect(const canvas_t *c, int i) {
    if (i < 0 || i >= c->dirty_count) return NULL;
    return &c->dirty[i];
}

canvas_rect_t canvas_dirty_bounds(const canvas_t *c) {
    canvas_rect_t r = { 0, 0, 0, 0 };
    if (c->dirty_count == 0) return r;
    int x0 = CANVAS_W, y0 = CANVAS_H, x1 = 0, y1 = 0;
    for (int i = 0; i < c->dirty_count; i++) {
        const canvas_rect_t *d = &c->dirty[i];
        if (d->x < x0) x0 = d->x;
        if (d->y < y0) y0 = d->y;
        if (d->x + d->w > x1) x1 = d->x + d->w;
        if (d->y + d->h > y1) y1 = d->y + d->h;
    }
    r.x = x0; r.y = y0; r.w = x1 - x0; r.h = y1 - y0;
    return r;
}

static void add_dirty(canvas_t *c, int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    int x0 = iclamp(x, 0, CANVAS_W);
    int y0 = iclamp(y, 0, CANVAS_H);
    int x1 = iclamp(x + w, 0, CANVAS_W);
    int y1 = iclamp(y + h, 0, CANVAS_H);
    w = x1 - x0; h = y1 - y0;
    if (w <= 0 || h <= 0) return;
    for (int i = 0; i < c->dirty_count; i++) {
        canvas_rect_t *d = &c->dirty[i];
        int d_x1 = d->x + d->w, d_y1 = d->y + d->h;
        if (x0 <= d_x1 && x1 >= d->x && y0 <= d_y1 && y1 >= d->y) {
            /* Merge into the union of both rectangles. Moving the origin must
               not shrink the far edge: recompute the size from the merged
               edges, or dirty pixels would be dropped. */
            int nx0 = x0 < d->x ? x0 : d->x;
            int ny0 = y0 < d->y ? y0 : d->y;
            int nx1 = x1 > d_x1 ? x1 : d_x1;
            int ny1 = y1 > d_y1 ? y1 : d_y1;
            d->x = (int16_t)nx0;
            d->y = (int16_t)ny0;
            d->w = (int16_t)(nx1 - nx0);
            d->h = (int16_t)(ny1 - ny0);
            return;
        }
    }
    if (c->dirty_count < CANVAS_MAX_DIRTY) {
        canvas_rect_t *d = &c->dirty[c->dirty_count++];
        d->x = (int16_t)x0; d->y = (int16_t)y0;
        d->w = (int16_t)w;  d->h = (int16_t)h;
        return;
    }
    c->dirty_count = 1;
    c->dirty[0].x = 0; c->dirty[0].y = 0;
    c->dirty[0].w = CANVAS_W; c->dirty[0].h = CANVAS_H;
}
/* ------------------------------------------------------------------ */
/* Lifecycle                                                           */
/* ------------------------------------------------------------------ */

void canvas_init(canvas_t *c, uint16_t *pixels, uint16_t bg) {
    c->pixels = pixels;
    for (int i = 0; i < CANVAS_W * CANVAS_H; i++) pixels[i] = bg;
    c->dirty_count = 0;
}

void canvas_clear(canvas_t *c, uint16_t rgb) {
    for (int i = 0; i < CANVAS_W * CANVAS_H; i++) c->pixels[i] = rgb;
    c->dirty_count = 1;
    c->dirty[0].x = 0; c->dirty[0].y = 0;
    c->dirty[0].w = CANVAS_W; c->dirty[0].h = CANVAS_H;
}

/* ------------------------------------------------------------------ */
/* Primitives                                                          */
/* ------------------------------------------------------------------ */

void canvas_fill_rect(canvas_t *c, int x, int y, int w, int h, uint16_t rgb) {
    int x0 = imax(x, 0), y0 = imax(y, 0);
    int x1 = imin(x + w, CANVAS_W), y1 = imin(y + h, CANVAS_H);
    for (int row = y0; row < y1; row++)
        for (int col = x0; col < x1; col++)
            c->pixels[row * CANVAS_W + col] = rgb;
    add_dirty(c, x0, y0, x1 - x0, y1 - y0);
}

void canvas_fill_rect_c(canvas_t *c, int x, int y, int w, int h, canvas_colour_t col) {
    canvas_fill_rect(c, x, y, w, h, canvas_palette[col < C_COUNT ? col : C_BLACK]);
}

void canvas_stroke_rect(canvas_t *c, int x, int y, int w, int h, uint16_t rgb) {
    canvas_fill_rect(c, x, y, w, 1, rgb);
    canvas_fill_rect(c, x, y + h - 1, w, 1, rgb);
    canvas_fill_rect(c, x, y + 1, 1, h - 2, rgb);
    canvas_fill_rect(c, x + w - 1, y + 1, 1, h - 2, rgb);
}

void canvas_round_rect(canvas_t *c, int x, int y, int w, int h, int r, uint16_t rgb) {
    int x0 = imax(x, 0), y0 = imax(y, 0);
    int x1 = imin(x + w, CANVAS_W), y1 = imin(y + h, CANVAS_H);
    if (r < 0) r = 0;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    for (int row = y0; row < y1; row++) {
        int in_row = row - y, in_row_bot = (y + h - 1) - row;
        int near = in_row < r || in_row_bot < r;
        for (int col = x0; col < x1; col++) {
            if (!near) { c->pixels[row * CANVAS_W + col] = rgb; continue; }
            int in_col = col - x, in_col_right = (x + w - 1) - col;
            if (in_col >= r && in_col_right >= r) { c->pixels[row * CANVAS_W + col] = rgb; continue; }
            int dx, dy;
            if (in_col < r && in_row < r) { dx = in_col; dy = in_row; }
            else if (in_col_right < r && in_row < r) { dx = in_col_right; dy = in_row; }
            else if (in_col < r && in_row_bot < r) { dx = in_col; dy = in_row_bot; }
            else if (in_col_right < r && in_row_bot < r) { dx = in_col_right; dy = in_row_bot; }
            else { c->pixels[row * CANVAS_W + col] = rgb; continue; }
            if ((dx - r + 1) * (dx - r + 1) + (dy - r + 1) * (dy - r + 1) <= r * r)
                c->pixels[row * CANVAS_W + col] = rgb;
        }
    }
    add_dirty(c, x0, y0, x1 - x0, y1 - y0);
}

void canvas_hbar(canvas_t *c, int x, int y, int w, int h, int value, int max,
                 uint16_t fg, uint16_t bg) {
    if (max < 1) max = 1;
    if (value < 0) value = 0;
    if (value > max) value = max;
    int fill_w = (value * w + max / 2) / max;
    if (fill_w > 0) canvas_fill_rect(c, x, y, fill_w, h, fg);
    if (fill_w < w) canvas_fill_rect(c, x + fill_w, y, w - fill_w, h, bg);
}

void canvas_vbar(canvas_t *c, int x, int y, int w, int h, int value, int max,
                 uint16_t fg, uint16_t bg) {
    if (max < 1) max = 1;
    if (value < 0) value = 0;
    if (value > max) value = max;
    int fill_h = (value * h + max / 2) / max;
    if (fill_h > 0) canvas_fill_rect(c, x, y + h - fill_h, w, fill_h, fg);
    if (fill_h < h) canvas_fill_rect(c, x, y, w, h - fill_h, bg);
}

void canvas_polyline(canvas_t *c, int n, const int16_t *points, uint16_t rgb) {
    if (n < 4 || (n & 1)) return;
    for (int i = 0; i + 3 < n; i += 2) {
        int x0 = points[i], y0 = points[i + 1];
        int x1 = points[i + 2], y1 = points[i + 3];
        int dx = x1 > x0 ? x1 - x0 : x0 - x1;
        int dy = y1 > y0 ? y1 - y0 : y0 - y1;
        int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        int err = dx - dy;
        int cx = x0, cy = y0;
        for (;;) {
            set_px(c, cx, cy, rgb);
            if (cx == x1 && cy == y1) break;
            int e2 = err * 2;
            if (e2 > -dy) { err -= dy; cx += sx; }
            if (e2 < dx) { err += dx; cy += sy; }
        }
    }
    int px0 = CANVAS_W, py0 = CANVAS_H, px1 = 0, py1 = 0;
    for (int i = 0; i + 1 < n; i += 2) {
        int pxi = points[i], pyi = points[i + 1];
        if (pxi < px0) px0 = pxi;
        if (pyi < py0) py0 = pyi;
        if (pxi > px1) px1 = pxi;
        if (pyi > py1) py1 = pyi;
    }
    add_dirty(c, px0, py0, px1 - px0 + 1, py1 - py0 + 1);
}

/* ------------------------------------------------------------------ */
/* ------------------------------------------------------------------ */
/* Fonts                                                               */
/* ------------------------------------------------------------------ */

/* 3x5 font, three columns per glyph, bit 0 = top row. ASCII 0x20..0x5F. */
static const uint8_t k_font3x5[64][3] = {
    [' ' - 0x20] = { 0x00, 0x00, 0x00 },
    ['!' - 0x20] = { 0x00, 0x17, 0x00 },
    ['#' - 0x20] = { 0x0A, 0x1F, 0x0A },
    ['%' - 0x20] = { 0x19, 0x04, 0x13 },
    ['(' - 0x20] = { 0x00, 0x0E, 0x11 },
    [')' - 0x20] = { 0x11, 0x0E, 0x00 },
    ['*' - 0x20] = { 0x0A, 0x04, 0x0A },
    ['+' - 0x20] = { 0x04, 0x0E, 0x04 },
    [',' - 0x20] = { 0x00, 0x18, 0x10 },
    ['-' - 0x20] = { 0x04, 0x04, 0x04 },
    ['.' - 0x20] = { 0x00, 0x10, 0x00 },
    ['/' - 0x20] = { 0x10, 0x04, 0x01 },
    ['0' - 0x20] = { 0x1F, 0x11, 0x1F },
    ['1' - 0x20] = { 0x12, 0x1F, 0x10 }, /* flag + stem + base: reads as 1, not I */
    ['2' - 0x20] = { 0x1D, 0x15, 0x17 },
    ['3' - 0x20] = { 0x15, 0x15, 0x1F },
    ['4' - 0x20] = { 0x07, 0x04, 0x1F },
    ['5' - 0x20] = { 0x17, 0x15, 0x1D },
    ['6' - 0x20] = { 0x1F, 0x15, 0x1D },
    ['7' - 0x20] = { 0x01, 0x01, 0x1F },
    ['8' - 0x20] = { 0x1F, 0x15, 0x1F },
    ['9' - 0x20] = { 0x17, 0x15, 0x1F },
    [':' - 0x20] = { 0x00, 0x0A, 0x00 },
    [';' - 0x20] = { 0x00, 0x1A, 0x00 },
    ['<' - 0x20] = { 0x04, 0x0A, 0x11 },
    ['=' - 0x20] = { 0x0A, 0x0A, 0x0A },
    ['>' - 0x20] = { 0x11, 0x0A, 0x04 },
    ['?' - 0x20] = { 0x01, 0x15, 0x02 },
    ['A' - 0x20] = { 0x1E, 0x05, 0x1E },
    ['B' - 0x20] = { 0x1F, 0x15, 0x0A },
    ['C' - 0x20] = { 0x0E, 0x11, 0x11 },
    ['D' - 0x20] = { 0x1F, 0x11, 0x0E },
    ['E' - 0x20] = { 0x1F, 0x15, 0x11 },
    ['F' - 0x20] = { 0x1F, 0x05, 0x01 },
    ['G' - 0x20] = { 0x0E, 0x11, 0x1D },
    ['H' - 0x20] = { 0x1F, 0x04, 0x1F },
    ['I' - 0x20] = { 0x11, 0x1F, 0x11 },
    ['J' - 0x20] = { 0x18, 0x10, 0x0F },
    ['K' - 0x20] = { 0x1F, 0x04, 0x1B },
    ['L' - 0x20] = { 0x1F, 0x10, 0x10 },
    ['M' - 0x20] = { 0x1F, 0x02, 0x1F },
    ['N' - 0x20] = { 0x1F, 0x06, 0x1F },
    ['O' - 0x20] = { 0x0E, 0x11, 0x0E },
    ['P' - 0x20] = { 0x1F, 0x05, 0x02 },
    ['Q' - 0x20] = { 0x1E, 0x11, 0x0F },
    ['R' - 0x20] = { 0x1F, 0x05, 0x1A },
    ['S' - 0x20] = { 0x12, 0x15, 0x09 },
    ['T' - 0x20] = { 0x01, 0x1F, 0x01 },
    ['U' - 0x20] = { 0x1F, 0x10, 0x1F },
    ['V' - 0x20] = { 0x0F, 0x10, 0x0F },
    ['W' - 0x20] = { 0x07, 0x0C, 0x07 },
    ['X' - 0x20] = { 0x1B, 0x04, 0x1B },
    ['Y' - 0x20] = { 0x03, 0x1C, 0x03 },
    ['Z' - 0x20] = { 0x19, 0x15, 0x13 },
    ['_' - 0x20] = { 0x10, 0x10, 0x10 },
};

static int fold_char(int ch) {
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 'A';
    return ch;
}

static void draw_glyph_3x5_s(canvas_t *c, int x, int y, int gi, uint16_t rgb, int s) {
    if (gi < 0 || gi >= 64) return;
    const uint8_t *g = k_font3x5[gi];
    for (int col = 0; col < 3; col++) {
        uint8_t bits = g[col];
        for (int row = 0; row < 5; row++) {
            if (bits & (1u << row)) {
                for (int dy = 0; dy < s; dy++)
                    for (int dx = 0; dx < s; dx++)
                        set_px(c, x + col * s + dx, y + row * s + dy, rgb);
            }
        }
    }
}

int canvas_text(canvas_t *c, int x, int y, const char *text, uint16_t rgb) {
    int ox = x;
    for (; text && *text; text++) {
        int ch = fold_char((unsigned char)*text);
        if (ch < 0x20 || ch > 0x5F) ch = '?';
        draw_glyph_3x5_s(c, x, y, ch - 0x20, rgb, 2);
        x += 8;
    }
    add_dirty(c, ox, y, x - ox, 12);
    return x;
}

int canvas_text_small(canvas_t *c, int x, int y, const char *text, uint16_t rgb) {
    int ox = x;
    for (; text && *text; text++) {
        int ch = fold_char((unsigned char)*text);
        if (ch < 0x20 || ch > 0x5F) ch = '?';
        draw_glyph_3x5_s(c, x, y, ch - 0x20, rgb, 1);
        x += 4;
    }
    add_dirty(c, ox, y, x - ox, 5);
    return x;
}

/* 5x7 header font, 5 columns per glyph, bit 0 = top row. Only the printable
 * ASCII range is needed; entries left zero are blank. A real header font keeps
 * W/V/M legible at panel distance (the 3x5 font's W reads like H when scaled). */
static const uint8_t k_font5x7[64][5] = {
    [' ' - 0x20] = { 0x00, 0x00, 0x00, 0x00, 0x00 },
    ['!' - 0x20] = { 0x00, 0x00, 0x5F, 0x00, 0x00 },
    ['(' - 0x20] = { 0x00, 0x1C, 0x22, 0x41, 0x00 },
    [')' - 0x20] = { 0x00, 0x41, 0x22, 0x1C, 0x00 },
    ['+' - 0x20] = { 0x08, 0x08, 0x3E, 0x08, 0x08 },
    [',' - 0x20] = { 0x00, 0x50, 0x30, 0x00, 0x00 },
    ['-' - 0x20] = { 0x08, 0x08, 0x08, 0x08, 0x08 },
    ['.' - 0x20] = { 0x00, 0x60, 0x60, 0x00, 0x00 },
    ['/' - 0x20] = { 0x20, 0x10, 0x08, 0x04, 0x02 },
    ['0' - 0x20] = { 0x3E, 0x51, 0x49, 0x45, 0x3E },
    ['1' - 0x20] = { 0x00, 0x42, 0x7F, 0x40, 0x00 },
    ['2' - 0x20] = { 0x42, 0x61, 0x51, 0x49, 0x46 },
    ['3' - 0x20] = { 0x21, 0x41, 0x45, 0x4B, 0x31 },
    ['4' - 0x20] = { 0x18, 0x14, 0x12, 0x7F, 0x10 },
    ['5' - 0x20] = { 0x27, 0x45, 0x45, 0x45, 0x39 },
    ['6' - 0x20] = { 0x3C, 0x4A, 0x49, 0x49, 0x30 },
    ['7' - 0x20] = { 0x01, 0x71, 0x09, 0x05, 0x03 },
    ['8' - 0x20] = { 0x36, 0x49, 0x49, 0x49, 0x36 },
    ['9' - 0x20] = { 0x06, 0x49, 0x49, 0x29, 0x1E },
    [':' - 0x20] = { 0x00, 0x36, 0x36, 0x00, 0x00 },
    ['<' - 0x20] = { 0x08, 0x14, 0x22, 0x41, 0x00 },
    ['=' - 0x20] = { 0x14, 0x14, 0x14, 0x14, 0x14 },
    ['>' - 0x20] = { 0x00, 0x41, 0x22, 0x14, 0x08 },
    ['?' - 0x20] = { 0x02, 0x01, 0x51, 0x09, 0x06 },
    ['A' - 0x20] = { 0x7C, 0x12, 0x11, 0x12, 0x7C },
    ['B' - 0x20] = { 0x7F, 0x49, 0x49, 0x49, 0x36 },
    ['C' - 0x20] = { 0x3E, 0x41, 0x41, 0x41, 0x22 },
    ['D' - 0x20] = { 0x7F, 0x41, 0x41, 0x22, 0x1C },
    ['E' - 0x20] = { 0x7F, 0x49, 0x49, 0x49, 0x41 },
    ['F' - 0x20] = { 0x7F, 0x09, 0x09, 0x09, 0x01 },
    ['G' - 0x20] = { 0x3E, 0x41, 0x49, 0x49, 0x7A },
    ['H' - 0x20] = { 0x7F, 0x08, 0x08, 0x08, 0x7F },
    ['I' - 0x20] = { 0x00, 0x41, 0x7F, 0x41, 0x00 },
    ['J' - 0x20] = { 0x20, 0x40, 0x41, 0x3F, 0x01 },
    ['K' - 0x20] = { 0x7F, 0x08, 0x14, 0x22, 0x41 },
    ['L' - 0x20] = { 0x7F, 0x40, 0x40, 0x40, 0x40 },
    ['M' - 0x20] = { 0x7F, 0x02, 0x0C, 0x02, 0x7F },
    ['N' - 0x20] = { 0x7F, 0x04, 0x08, 0x10, 0x7F },
    ['O' - 0x20] = { 0x3E, 0x41, 0x41, 0x41, 0x3E },
    ['P' - 0x20] = { 0x7F, 0x09, 0x09, 0x09, 0x06 },
    ['Q' - 0x20] = { 0x3E, 0x41, 0x51, 0x21, 0x5E },
    ['R' - 0x20] = { 0x7F, 0x09, 0x19, 0x29, 0x46 },
    ['S' - 0x20] = { 0x46, 0x49, 0x49, 0x49, 0x31 },
    ['T' - 0x20] = { 0x01, 0x01, 0x7F, 0x01, 0x01 },
    ['U' - 0x20] = { 0x3F, 0x40, 0x40, 0x40, 0x3F },
    ['V' - 0x20] = { 0x0F, 0x10, 0x70, 0x10, 0x0F },
    ['W' - 0x20] = { 0x3F, 0x40, 0x38, 0x40, 0x3F },
    ['X' - 0x20] = { 0x63, 0x14, 0x08, 0x14, 0x63 },
    ['Y' - 0x20] = { 0x07, 0x08, 0x70, 0x08, 0x07 },
    ['Z' - 0x20] = { 0x61, 0x51, 0x49, 0x45, 0x43 },
    ['_' - 0x20] = { 0x40, 0x40, 0x40, 0x40, 0x40 },
};

static void draw_glyph_5x7_s(canvas_t *c, int x, int y, int gi, uint16_t rgb, int s) {
    const uint8_t *g = k_font5x7[gi];
    for (int col = 0; col < 5; col++) {
        for (int row = 0; row < 7; row++) {
            if ((g[col] >> row) & 1) {
                canvas_fill_rect(c, x + col * s, y + row * s, s, s, rgb);
            }
        }
    }
}

/* 5x7 header font at 2x: 10x14 glyph, 12px pitch. */
int canvas_text_header(canvas_t *c, int x, int y, const char *text, uint16_t rgb) {
    int ox = x;
    for (; text && *text; text++) {
        int ch = fold_char((unsigned char)*text);
        if (ch < 0x20 || ch > 0x5F) ch = '?';
        draw_glyph_5x7_s(c, x, y, ch - 0x20, rgb, 2);
        x += 12;
    }
    add_dirty(c, ox, y, x - ox, 14);
    return x;
}

/* 5x7 header font at 1x: 5x7 glyph, 6px pitch. For one-line hints that must
 * stay legible (the graph footer) without the 3x5 font's ambiguous W. */
int canvas_text_header_small(canvas_t *c, int x, int y, const char *text, uint16_t rgb) {
    int ox = x;
    for (; text && *text; text++) {
        int ch = fold_char((unsigned char)*text);
        if (ch < 0x20 || ch > 0x5F) ch = '?';
        draw_glyph_5x7_s(c, x, y, ch - 0x20, rgb, 1);
        x += 6;
    }
    add_dirty(c, ox, y, x - ox, 7);
    return x;
}

#ifndef BAX_FREESTANDING
/* ------------------------------------------------------------------ */
/* PPM output                                                          */
/* ------------------------------------------------------------------ */

size_t canvas_ppm_size(void) {
    return 32 + CANVAS_W * CANVAS_H * 3;
}

static uint8_t r5_g3(uint16_t c) { return (uint8_t)(((c >> 11) & 0x1F) << 3); }
static uint8_t g6_g2(uint16_t c) { return (uint8_t)(((c >> 5) & 0x3F) << 2); }
static uint8_t b5_g3(uint16_t c) { return (uint8_t)((c & 0x1F) << 3); }

size_t canvas_ppm_write(const canvas_t *c, char *buf) {
    if (!buf) return 0;
    size_t n = (size_t)snprintf(buf, 32, "P6\n%d %d\n255\n", CANVAS_W, CANVAS_H);
    for (int y = 0; y < CANVAS_H; y++) {
        for (int x = 0; x < CANVAS_W; x++) {
            uint16_t px = c->pixels[y * CANVAS_W + x];
            buf[n++] = (char)r5_g3(px);
            buf[n++] = (char)g6_g2(px);
            buf[n++] = (char)b5_g3(px);
        }
    }
    return n;
}
#endif /* BAX_FREESTANDING */
