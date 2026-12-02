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

#include "grid.h"
#include "bax_libc.h"
#include "glyphs.h"

static uint8_t fold(uint8_t ch) {
    return (ch >= 'a' && ch <= 'z') ? (uint8_t)(ch - 'a' + 'A') : ch;
}

void grid_clear(grid_t *g, uint8_t attr) {
    for (int r = 0; r < GRID_ROWS; r++) {
        for (int c = 0; c < GRID_COLS; c++) {
            g->cell[r][c].ch = ' ';
            g->cell[r][c].attr = attr;
        }
    }
}

void grid_put(grid_t *g, int col, int row, uint8_t ch, uint8_t attr) {
    if (col < 0 || col >= GRID_COLS || row < 0 || row >= GRID_ROWS) return;
    ch = fold(ch);
    /* Song text can hold any character (a hit named "|", say). The font cannot draw
       it, so show '?' rather than a blank gap that reads as a space. */
    if (!glyph_defined(ch)) ch = '?';
    g->cell[row][col].ch = ch;
    g->cell[row][col].attr = attr;
}

int grid_text(grid_t *g, int col, int row, const char *text, uint8_t attr) {
    for (; text && *text && col < GRID_COLS; text++, col++) {
        grid_put(g, col, row, (uint8_t)*text, attr);
    }
    return col;
}

int grid_field(grid_t *g, int col, int row, int width, const char *text, uint8_t attr) {
    int i = 0;
    for (; i < width && text && text[i]; i++) grid_put(g, col + i, row, (uint8_t)text[i], attr);
    for (; i < width; i++) grid_put(g, col + i, row, ' ', attr);
    return col + width;
}

int grid_field_right(grid_t *g, int col, int row, int width, const char *text, uint8_t attr) {
    int n = text ? (int)strlen(text) : 0;
    if (n > width) n = width;
    int pad = width - n;
    for (int i = 0; i < pad; i++) grid_put(g, col + i, row, ' ', attr);
    for (int i = 0; i < n; i++) grid_put(g, col + pad + i, row, (uint8_t)text[i], attr);
    return col + width;
}

void grid_fill(grid_t *g, int col, int row, int n, uint8_t ch, uint8_t attr) {
    for (int i = 0; i < n; i++) grid_put(g, col + i, row, ch, attr);
}

void grid_int(grid_t *g, int col, int row, int width, int value, uint8_t attr) {
    char buf[16];
    bax_snprintf(buf, sizeof(buf), "%d", value);
    grid_field_right(g, col, row, width, buf, attr);
}

void grid_hbar(grid_t *g, int col, int row, int cells, int value, int max, uint8_t fg, uint8_t bg) {
    if (max < 1) max = 1;
    if (value < 0) value = 0;
    if (value > max) value = max;
    int halves = (value * cells * 2 + max / 2) / max;
    for (int i = 0; i < cells; i++) {
        int h = halves - i * 2;
        uint8_t ch = h >= 2 ? GCH_FULL : (h == 1 ? GCH_LHALF : GCH_SHADE);
        grid_put(g, col + i, row, ch, h > 0 ? fg : bg);
    }
}

void grid_attr(grid_t *g, int col, int row, int n, uint8_t attr) {
    for (int i = 0; i < n; i++) {
        int c = col + i;
        if (c < 0 || c >= GRID_COLS || row < 0 || row >= GRID_ROWS) continue;
        g->cell[row][c].attr = attr;
    }
}

static int cell_differs(const grid_cell_t *a, const grid_cell_t *b) {
    return a->ch != b->ch || a->attr != b->attr;
}

int grid_diff_count(const grid_t *shown, const grid_t *want) {
    int n = 0;
    for (int r = 0; r < GRID_ROWS; r++) {
        for (int c = 0; c < GRID_COLS; c++) {
            if (cell_differs(&shown->cell[r][c], &want->cell[r][c])) n++;
        }
    }
    return n;
}

int grid_flush(grid_t *shown, const grid_t *want, grid_run_fn fn, void *ctx) {
    int sent = 0;
    for (int r = 0; r < GRID_ROWS; r++) {
        int c = 0;
        while (c < GRID_COLS) {
            if (!cell_differs(&shown->cell[r][c], &want->cell[r][c])) {
                c++;
                continue;
            }
            int start = c;
            while (c < GRID_COLS && cell_differs(&shown->cell[r][c], &want->cell[r][c])) c++;
            /* Bridge a single unchanged cell between two changed ones: one
               window is cheaper than two. */
            while (c + 1 < GRID_COLS && !cell_differs(&shown->cell[r][c], &want->cell[r][c]) &&
                   cell_differs(&shown->cell[r][c + 1], &want->cell[r][c + 1])) {
                c += 2;
                while (c < GRID_COLS && cell_differs(&shown->cell[r][c], &want->cell[r][c])) c++;
            }
            if (fn) fn(ctx, start, r, &want->cell[r][start], c - start);
            sent += c - start;
        }
    }
    memcpy(shown, want, sizeof(*shown));
    return sent;
}

void grid_snapshot(const grid_t *g, char *buf) {
    size_t n = 0;
    for (int r = 0; r < GRID_ROWS; r++) {
        for (int c = 0; c < GRID_COLS; c++) {
            uint8_t ch = g->cell[r][c].ch;
            buf[n++] = ch >= 0x80 ? '#' : (char)ch;
        }
        buf[n++] = '\n';
    }
    buf[n] = '\0';
}
