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

#include "glyphs.h"
#include "grid.h"

/* 3x5 font, three columns per glyph, bit 0 = top row. ASCII 0x20..0x5F; lower
 * case is folded to upper by the grid. */
static const uint8_t k_font[64][3] = {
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
    ['W' - 0x20] = { 0x1F, 0x08, 0x1F },
    ['X' - 0x20] = { 0x1B, 0x04, 0x1B },
    ['Y' - 0x20] = { 0x03, 0x1C, 0x03 },
    ['Z' - 0x20] = { 0x19, 0x15, 0x13 },
    ['_' - 0x20] = { 0x10, 0x10, 0x10 },
};

int glyph_defined(uint8_t ch) {
    if (ch == ' ') return 1;
    if (ch >= 0x20 && ch <= 0x5F) {
        return (k_font[ch - 0x20][0] | k_font[ch - 0x20][1] | k_font[ch - 0x20][2]) != 0;
    }
    return ch >= GCH_BAR1 && ch <= GCH_HOLD;
}

int glyph_pixel(uint8_t ch, int px, int py) {
    if (ch < 0x80) {
        if (ch < 0x20 || ch > 0x5F) return 0;
        if (px < 2 || px >= 8 || py < 1 || py >= 11) return 0;
        int gx = (px - 2) >> 1;
        int gy = (py - 1) >> 1;
        return (k_font[ch - 0x20][gx] >> gy) & 1;
    }
    if (ch >= GCH_BAR1 && ch <= GCH_BAR8) {
        int h = (int)(ch - GCH_BAR1) + 1; /* eighths of the cell, filled from the bottom */
        int top = GRID_CELL_H - (h * GRID_CELL_H + 4) / 8;
        return px >= 1 && px < 9 && py >= top;
    }
    switch (ch) {
        case GCH_FULL:
            return 1;
        case GCH_LHALF:
            return px < GRID_CELL_W / 2;
        case GCH_PLAY: {
            int d = py < 6 ? py : 11 - py; /* widest in the middle */
            return py >= 1 && py <= 10 && px >= 2 && px < 2 + (d * 8) / 5;
        }
        case GCH_UP: {
            if (py < 1 || py > 10) return 0;
            int d = py - 1;
            if (d < 5) return px >= 5 - d && px <= 4 + d;
            return px >= 4 && px <= 5;
        }
        case GCH_DOWN: {
            if (py < 1 || py > 10) return 0;
            int d = 10 - py;
            if (d < 5) return px >= 5 - d && px <= 4 + d;
            return px >= 4 && px <= 5;
        }
        case GCH_DOT:
            return px >= 3 && px < 7 && py >= 4 && py < 8;
        case GCH_SHADE:
            return (((px >> 1) + (py >> 1)) & 1) != 0;
        case GCH_HOLD:
            return py >= 5 && py <= 6;
        default:
            return 0;
    }
}
