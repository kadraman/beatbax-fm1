/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 BeatBax FM-1 contributors
 *
 * Feature 005 (T004): panel graphics for the composer. See gfx.h.
 *
 * Panel: ST7789, 240x240, RGB565, bytes swapped on the wire (same init and
 * transfer rules as player.c, which is the verified bring-up). The grid is
 * 24 x 20 cells of 10 x 12 px, so it covers the whole panel exactly.
 *
 * A cell's pixels come from host/composer/glyphs.c (lit or unlit), one pixel
 * row at a time into a 480-byte row buffer, so no frame buffer is needed.
 */
#include <stdint.h>

#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_lcd_hw.h"

#include "gfx.h"
#include "glyphs.h"
#include "canvas.h"

/* RGB565, then byte-swapped for the wire. */
#define SWAP16(x) ((uint16_t)((((x) >> 8) | ((x) << 8)) & 0xFFFFu))

static const uint16_t k_palette[GC_COUNT] = {
    [GC_BLACK] = 0x0000,
    [GC_WHITE] = 0xFFFF,
    [GC_DIM] = 0x39E7,
    [GC_GREY] = 0x8410,
    [GC_BLUE] = 0x001F,
    [GC_CYAN] = 0x07FF,
    [GC_GREEN] = 0x07E0,
    [GC_YELLOW] = 0xFFE0,
    [GC_ORANGE] = 0xFD20,
    [GC_RED] = 0xF800,
    [GC_MAGENTA] = 0xF81F,
};

static uint16_t row_px[GRID_COLS * GRID_CELL_W];
static grid_t shown;
static uint8_t shown_valid;

static void lcd_cmd(uint8_t c, const uint8_t *d, uint32_t n)
{
    static uint8_t buf[4];
    uint32_t i;
    fm1_lcd_send_cmd(c);
    fm1_lcd_wait();
    fm1_lcd_deselect();
    if (!n)
        return;
    for (i = 0; i < n; i++)
        buf[i] = d[i];
    fm1_lcd_send_data(buf, n);
    fm1_lcd_wait();
    fm1_lcd_deselect();
}

static void delay_ms_fed(uint32_t n)
{
    while (n--) {
        fm1_wdt_feed();
        fm1_delay_ms(1);
    }
}

/* Set the window and start a RAM write. All coordinates are < 240. */
static void lcd_window(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    uint8_t a[4];
    a[0] = 0;
    a[1] = (uint8_t)x;
    a[2] = 0;
    a[3] = (uint8_t)(x + w - 1u);
    lcd_cmd(0x2A, a, 4);
    a[1] = (uint8_t)y;
    a[3] = (uint8_t)(y + h - 1u);
    lcd_cmd(0x2B, a, 4);
    lcd_cmd(0x2C, 0, 0);
}

void gfx_fill(uint8_t palette_index)
{
    uint32_t i, y;
    uint16_t px = SWAP16(k_palette[palette_index < GC_COUNT ? palette_index : GC_BLACK]);
    for (i = 0; i < GRID_COLS * GRID_CELL_W; i++)
        row_px[i] = px;
    lcd_window(0, 0, 240, 240);
    for (y = 0; y < 240u; y++) {
        fm1_lcd_send_data(row_px, 240u * 2u);
        fm1_lcd_wait();
        fm1_lcd_deselect();
    }
    shown_valid = 0;
}

void gfx_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t rgb565)
{
    uint32_t i;
    if (!w || !h || x + w > 240u || y + h > 240u)
        return;
    for (i = 0; i < w; i++)
        row_px[i] = SWAP16(rgb565);
    lcd_window(x, y, w, h);
    for (i = 0; i < h; i++) {
        fm1_lcd_send_data(row_px, w * 2u);
        fm1_lcd_wait();
        fm1_lcd_deselect();
    }
    shown_valid = 0;
}

void gfx_init(void)
{
    static const uint8_t colmod = 0x55, madctl = 0x00;
    fm1_lcd_hw_init();
    delay_ms_fed(50);
    lcd_cmd(0x01, 0, 0);
    delay_ms_fed(150);
    lcd_cmd(0x11, 0, 0);
    delay_ms_fed(120);
    lcd_cmd(0x3A, &colmod, 1);
    lcd_cmd(0x36, &madctl, 1);
    lcd_cmd(0x21, 0, 0);
    lcd_cmd(0x13, 0, 0);
    lcd_cmd(0x29, 0, 0);
    fm1_lcd_baud(4);
    gfx_fill(GC_BLACK);
}

void gfx_invalidate(void)
{
    shown_valid = 0;
}

/* Send one run of cells in a row: one window, one DMA per pixel row. */
static void send_run(int col, int row, const grid_cell_t *cells, int n)
{
    int py, i, px;
    uint32_t width = (uint32_t)n * GRID_CELL_W;
    lcd_window((uint32_t)col * GRID_CELL_W, (uint32_t)row * GRID_CELL_H, width, GRID_CELL_H);
    for (py = 0; py < GRID_CELL_H; py++) {
        uint32_t o = 0;
        for (i = 0; i < n; i++) {
            uint8_t attr = cells[i].attr;
            uint8_t ch = cells[i].ch;
            uint16_t fg = SWAP16(k_palette[GRID_FG(attr) < GC_COUNT ? GRID_FG(attr) : GC_WHITE]);
            uint16_t bg = SWAP16(k_palette[GRID_BG(attr) < GC_COUNT ? GRID_BG(attr) : GC_BLACK]);
            for (px = 0; px < GRID_CELL_W; px++)
                row_px[o++] = glyph_pixel(ch, px, py) ? fg : bg;
        }
        fm1_lcd_send_data(row_px, width * 2u);
        fm1_lcd_wait();
        fm1_lcd_deselect();
    }
}

static void run_cb(void *ctx, int col, int row, const grid_cell_t *cells, int n)
{
    (void)ctx;
    send_run(col, row, cells, n);
}

int gfx_present(const grid_t *want)
{
    int r, c;
    if (!shown_valid) {
        /* Everything differs: poison the remembered grid so each cell is sent. */
        for (r = 0; r < GRID_ROWS; r++)
            for (c = 0; c < GRID_COLS; c++) {
                shown.cell[r][c].ch = 0xFF;
                shown.cell[r][c].attr = 0xFF;
            }
        shown_valid = 1;
    }
    /* grid_flush is portable and host-tested; here the runs go to the panel. */
    return grid_flush(&shown, want, run_cb, (void *)0);
}

/* ---- Pixel canvas (feature 005 D9) ---- */

/* One byte-swapped scanline for the canvas blit. */
static uint16_t cv_row[CANVAS_W];

/* Send each dirty rect of the canvas to the panel and clear the dirty list.
 * Returns the number of pixels sent. Main loop only. */
int gfx_present_canvas(canvas_t *cv)
{
    int i, y, total = 0;
    for (i = 0; i < cv->dirty_count; i++) {
        const canvas_rect_t *r = &cv->dirty[i];
        uint32_t x = (uint32_t)r->x, y0 = (uint32_t)r->y;
        uint32_t w = (uint32_t)r->w, h = (uint32_t)r->h;
        lcd_window(x, y0, w, h);
        for (y = 0; y < (int)h; y++) {
            const uint16_t *src = &cv->pixels[(y0 + (uint32_t)y) * CANVAS_W + x];
            uint32_t o = 0, px;
            for (px = 0; px < w; px++)
                cv_row[o++] = SWAP16(src[px]);
            fm1_lcd_send_data(cv_row, w * 2u);
            fm1_lcd_wait();
            fm1_lcd_deselect();
        }
        total += (int)(w * h);
    }
    canvas_clear_dirty(cv);
    return total;
}
