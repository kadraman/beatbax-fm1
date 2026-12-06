/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 BeatBax FM-1 contributors
 *
 * Feature 009 + 010 on-device song engine self-test image for the M-VAVE FM-1.
 *
 * Runs the SAME engine sources the host tests use (host/song, host/render/gameboy)
 * on the AC791N against a fixed production pool in .bss, then shows PASS or FAIL:
 *
 *   1. parse an embedded `.bax`                       (song parse)
 *   2. write canonical text, compare length + FNV     (canonical writer)
 *   3. compile the song blob, compare fingerprint     (expand + lower + streaming peak scale)
 *   4. parse the largest tracked fixture the same way (feature 010: the budget's upper bound)
 *   5. parse the PASS song in an undersized pool: it MUST be refused with
 *      BAX_ERR_OUT_OF_MEMORY and leave the pool empty
 *   6. walk the previously-unvalidated SRAM span and prove it reads back (feature 010)
 *   7. repeat 1-3: identical fingerprints and identical pool high-water
 *
 * Expected values are computed on the host by tools/gen-selftest-data.py (from
 * engine_dump) into engine_selftest_data.h. Pool high-water, user-stack depth and
 * the extended-SRAM check are measured so they can be recorded in
 * docs/hardware/checklist-010.md.
 *
 * No audio is produced. The display, input rescue (hold PLAY at power-on),
 * USB-MIDI and OTA hooks mirror player.c so the image can be replaced over USB.
 * PLAY re-runs the test.
 *
 * The watchdog is fed from the timer ISR while the test runs: the whole-song peak
 * pass renders every frame of the song and takes seconds.
 */
#include <stdint.h>
#include <stdbool.h>

#define FELUCCA_CDC 0
#define FELUCCA_OTA 1
#define FELUCCA_ID "FM-1_1001"
#define FELUCCA_USB_MANUFACTURER "BeatBax"
#define FELUCCA_USB_PRODUCT "BeatBax FM-1"
/* Required by chip/usb.c MIDI ring producers (compiler barrier). */
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")

#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_timer.h"
#include "fm1_input.h"
#include "fm1_lcd_hw.h"
#include "fm1_flash.h"
#include "libc.c"
#include "usb.c"
#include "ota.c"

#include "bax_rt.h"
#include "gb_embed.h"
#include "gb_fingerprint.h"
#include "song_parse.h"
#include "song_write.h"

#include "engine_selftest_data.h"

extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _rt_start[], _rt_end[], _rt_load[];
extern char _ustack_top[]; /* _ustack_lo comes from fm1_guard.h; both are linker constants */
#define USTACK_LO ((uint32_t *)(uintptr_t)(uint32_t)(uintptr_t)_ustack_lo)
#define USTACK_TOP ((uint32_t *)(uintptr_t)(uint32_t)(uintptr_t)_ustack_top)
extern void isr_timer5(void);

enum { BB_BTN_PLAY = 12 };

/* Production engine pool (feature 010). Sized from the measured device high-water:
 * grassland_dash needs ~103 KB (host), the largest fixture ~204 KB, so 224 KB fits
 * both with headroom and lives in the RAM region extended by app.ld to 432 KB.
 * A second, undersized pool proves the engine still refuses cleanly (US2). */
#define BAX_POOL_BYTES (224u * 1024u)
#define BAX_POOL_SMALL (64u * 1024u)
static uint8_t g_pool[BAX_POOL_BYTES] __attribute__((aligned(8)));
static uint8_t g_pool_small[BAX_POOL_SMALL] __attribute__((aligned(8)));

#define DEVICE_RATE 44118u
#define STACK_PAINT 0xA5A5A5A5u

static volatile uint32_t ms;
static volatile uint32_t feed_in_isr; /* set while the self-test runs */

static uint32_t boots_ok;
static uint32_t boot_stage;
static struct {
    uint32_t magic, pending, failed;
} guard __attribute__((section(".noinit")));
static uint32_t fault_stage __attribute__((section(".noinit")));

/* No audio in this image; the vector table still references the ALNK0 handler. */
void fm1_alnk0_irq(void) {}

void fm1_timer5_irq(void)
{
    static uint32_t sub, last, acc;
    uint32_t t = fm1_ticks();
    fm1_timer5_ack();
    fm1_input_tick();
    if (feed_in_isr)
        fm1_wdt_feed();
    acc += t - last;
    last = t;
    while (acc >= 1000u * FM1_TICKS_PER_US) {
        acc -= 1000u * FM1_TICKS_PER_US;
        ms++;
    }
    if (++sub == 5u) {
        sub = 0;
        usb_poll();
    }
}

/* ---- LCD (ST7789 240x240 RGB565, bytes swapped on the wire); same as player.c ---- */

#define C(x) ((uint16_t)((((x) >> 8) | ((x) << 8)) & 0xFFFFu))
enum {
    RED = 0xF800,
    GRN = 0x07E0,
    BLU = 0x001F,
    WHT = 0xFFFF,
    BLK = 0,
    DIM = 0x2104,
    CYN = 0x07FF,
    YEL = 0xFFE0,
    MAG = 0xF81F
};
static uint16_t row_px[240];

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

static void lcd_init(void)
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
}

static void lcd_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t rgb)
{
    uint8_t a[4];
    uint32_t i;
    for (i = 0; i < w; i++)
        row_px[i] = C(rgb);
    a[0] = 0;
    a[1] = (uint8_t)x;
    a[2] = 0;
    a[3] = (uint8_t)(x + w - 1u);
    lcd_cmd(0x2A, a, 4);
    a[1] = (uint8_t)y;
    a[3] = (uint8_t)(y + h - 1u);
    lcd_cmd(0x2B, a, 4);
    lcd_cmd(0x2C, 0, 0);
    for (i = 0; i < h; i++) {
        fm1_lcd_send_data(row_px, w * 2u);
        fm1_lcd_wait();
        fm1_lcd_deselect();
    }
}

/* Tiny 3x5 glyphs (bit 0 = top row). 0-9 digits, then A-Z, then space. */
static const uint8_t GLYPH[][3] = {
    {0x1F, 0x11, 0x1F}, /* 0 */
    {0x00, 0x1F, 0x00}, /* 1 */
    {0x1D, 0x15, 0x17}, /* 2 */
    {0x15, 0x15, 0x1F}, /* 3 */
    {0x07, 0x04, 0x1F}, /* 4 */
    {0x17, 0x15, 0x1D}, /* 5 */
    {0x1F, 0x15, 0x1D}, /* 6 */
    {0x01, 0x01, 0x1F}, /* 7 */
    {0x1F, 0x15, 0x1F}, /* 8 */
    {0x17, 0x15, 0x1F}, /* 9 */
    {0x1E, 0x05, 0x1E}, /* A */
    {0x1F, 0x15, 0x0A}, /* B */
    {0x0E, 0x11, 0x11}, /* C */
    {0x1F, 0x11, 0x0E}, /* D */
    {0x1F, 0x15, 0x11}, /* E */
    {0x1F, 0x05, 0x01}, /* F */
    {0x0E, 0x11, 0x1D}, /* G */
    {0x1F, 0x04, 0x1F}, /* H */
    {0x11, 0x1F, 0x11}, /* I */
    {0x18, 0x10, 0x0F}, /* J */
    {0x1F, 0x04, 0x1B}, /* K */
    {0x1F, 0x10, 0x10}, /* L */
    {0x1F, 0x02, 0x1F}, /* M */
    {0x1F, 0x06, 0x1F}, /* N */
    {0x0E, 0x11, 0x0E}, /* O */
    {0x1F, 0x05, 0x02}, /* P */
    {0x1E, 0x11, 0x0F}, /* Q */
    {0x1F, 0x05, 0x1A}, /* R */
    {0x12, 0x15, 0x09}, /* S */
    {0x01, 0x1F, 0x01}, /* T */
    {0x1F, 0x10, 0x1F}, /* U */
    {0x0F, 0x10, 0x0F}, /* V */
    {0x1F, 0x08, 0x1F}, /* W */
    {0x1B, 0x04, 0x1B}, /* X */
    {0x03, 0x1C, 0x03}, /* Y */
    {0x19, 0x15, 0x13}, /* Z */
    {0x00, 0x00, 0x00}, /* (space) */
};

#define GLYPH_COUNT 37u

static uint32_t glyph_of(char c)
{
    if (c >= '0' && c <= '9')
        return (uint32_t)(c - '0');
    if (c >= 'A' && c <= 'Z')
        return 10u + (uint32_t)(c - 'A');
    if (c >= 'a' && c <= 'z')
        return 10u + (uint32_t)(c - 'a');
    return 36u;
}

static void lcd_glyph(uint32_t x, uint32_t y, uint32_t gi, uint16_t fg, uint16_t bg)
{
    uint32_t col, row;
    if (gi >= GLYPH_COUNT)
        return;
    for (col = 0; col < 3u; col++) {
        uint8_t bits = GLYPH[gi][col];
        for (row = 0; row < 5u; row++)
            lcd_rect(x + col * 2u, y + row * 2u, 2, 2, (bits & (1u << row)) ? fg : bg);
    }
}

/* 10 px pitch (6 px glyph + 4 px gap). */
static void lcd_text(uint32_t x, uint32_t y, const char *s, uint16_t fg, uint16_t bg)
{
    uint32_t i = 0;
    while (s[i]) {
        lcd_glyph(x + i * 10u, y, glyph_of(s[i]), fg, bg);
        i++;
    }
}

static void lcd_number(uint32_t x, uint32_t y, uint32_t v, uint16_t fg, uint16_t bg)
{
    uint8_t d[10];
    uint32_t n = 0, i = 0;
    if (!v)
        d[n++] = 0;
    while (v && n < 10u) {
        d[n++] = (uint8_t)(v % 10u);
        v /= 10u;
    }
    while (n)
        lcd_glyph(x + i++ * 10u, y, d[--n], fg, bg);
}

/* ---- self-test ---- */

typedef struct {
    uint8_t parse_ok;
    uint8_t write_ok;
    uint8_t compile_ok;
    uint8_t large_ok;    /* largest fixture parses/compiles/writes (feature 010) */
    uint8_t refuse_ok;
    uint8_t ram_ok;      /* extended SRAM span reads back (feature 010) */
    uint8_t repeat_ok;
    uint32_t canon_len, canon_fnv, blob_fnv;
    uint32_t large_canon_fnv, large_blob_fnv;
    uint32_t hw_first, hw_repeat, hw_large; /* pool high-water of each run, bytes */
    uint32_t pool_cap;
    uint32_t stack_depth; /* bytes of user stack touched */
    uint32_t stack_total; /* bytes of user stack available */
} selftest_result_t;

static selftest_result_t res;

/* One parse -> write -> compile -> free pass over an embedded song. Returns the
 * stage reached (0 parse failed, 1 write failed, 2 compile failed, 3 all ok). */
static int pass_once(const unsigned char *text, size_t text_len,
                     uint32_t expected_events, uint32_t expected_frames, uint32_t expected_scale,
                     uint32_t *canon_len, uint32_t *canon_fnv, uint32_t *blob_fnv, uint32_t *hw)
{
    bax_song_t song;
    bax_error_t err;
    char *canon = 0;
    size_t clen = 0;
    gb_song_blob_t blob;
    char errbuf[96];
    int stage = 0;

    bax_mem_reset_high_water();
    if (!bax_song_parse((const char *)text, text_len, &song, &err))
        goto done;
    stage = 1;
    if (!bax_song_write_alloc(&song, &canon, &clen)) {
        bax_song_free(&song);
        goto done;
    }
    *canon_len = (uint32_t)clen;
    *canon_fnv = gb_fingerprint_text(canon, clen);
    bax_free(canon);
    stage = 2;
    if (!gb_blob_build(&song, DEVICE_RATE, &blob, errbuf, sizeof(errbuf))) {
        bax_song_free(&song);
        goto done;
    }
    *blob_fnv = gb_fingerprint_blob(&blob);
    if (blob.event_count != expected_events || blob.total_frames != expected_frames ||
        blob.scale != expected_scale)
        *blob_fnv ^= 0xFFFFFFFFu; /* force a mismatch: header fields differ */
    gb_blob_free(&blob);
    bax_song_free(&song);
    stage = 3;
done:
    *hw = (uint32_t)bax_mem_high_water();
    return stage;
}

static int pool_empty(void)
{
    return bax_mem_in_use() == 0u && bax_mem_live_blocks() == 0u;
}

/* Feature 010: prove the previously-unvalidated SRAM span reads back what we
 * write. The app's own .bss (including the pool) already exercises the bottom of
 * the extended region via the engine; this walks the remainder up to the stack
 * guard word at _guard0. A mismatched read (or a bus fault from an unmapped span)
 * is a failure. */
static int ram_stress_ok(void)
{
    volatile uint32_t *p;
    uint32_t lo = (uint32_t)(uintptr_t)_bss_end;
    uint32_t hi = (uint32_t)(uintptr_t)_guard0;
    uint32_t seed = 0x9E3779B9u;
    if (lo > hi)
        return 0;
    lo = (lo + 3u) & ~3u;
    if (lo >= hi)
        return 1; /* nothing left to walk; the pool itself spans the extension */
    for (p = (volatile uint32_t *)(uintptr_t)lo; (uint32_t)(uintptr_t)p < hi; p++) {
        *p = seed;
        seed = seed * 1664525u + 1013904223u;
    }
    seed = 0x9E3779B9u;
    for (p = (volatile uint32_t *)(uintptr_t)lo; (uint32_t)(uintptr_t)p < hi; p++) {
        uint32_t want = seed;
        seed = seed * 1664525u + 1013904223u;
        if (*p != want)
            return 0;
    }
    return 1;
}

static __attribute__((noinline)) void run_selftest(void)
{
    uint32_t canon_len2 = 0, canon_fnv2 = 0, blob_fnv2 = 0, hw2 = 0;
    uint32_t large_len = 0;
    uint32_t *p;
    volatile uint32_t marker = 0; /* its address approximates the current stack position */
    uint32_t sp = (uint32_t)(uintptr_t)&marker;
    int stage;

    res.parse_ok = res.write_ok = res.compile_ok = res.large_ok = res.refuse_ok = res.ram_ok =
        res.repeat_ok = 0;
    res.canon_len = res.canon_fnv = res.blob_fnv = res.hw_first = res.hw_repeat = res.hw_large = 0;
    res.large_canon_fnv = res.large_blob_fnv = 0;

    /* Paint the unused user stack below the current frame, then measure how far
     * the engine digs. */
    for (p = USTACK_LO; (uint32_t)(uintptr_t)p + 256u < sp; p++)
        *(volatile uint32_t *)p = STACK_PAINT;

    feed_in_isr = 1;
    if (!bax_mem_use_pool(g_pool, sizeof(g_pool))) {
        feed_in_isr = 0;
        return;
    }
    res.pool_cap = (uint32_t)bax_mem_capacity();

    /* 1-3: PASS song (grassland_dash). */
    stage = pass_once(selftest_pass_text, sizeof(selftest_pass_text),
                      SELFTEST_PASS_EVENTS, SELFTEST_PASS_FRAMES, SELFTEST_PASS_SCALE,
                      &res.canon_len, &res.canon_fnv, &res.blob_fnv, &res.hw_first);
    res.parse_ok = stage >= 1;
    res.write_ok = stage >= 2 && res.canon_len == SELFTEST_PASS_CANON_LEN &&
                   res.canon_fnv == SELFTEST_PASS_CANON_FNV;
    res.compile_ok = stage == 3 && res.blob_fnv == SELFTEST_PASS_BLOB_FNV && pool_empty();

    /* 4: the largest tracked fixture must fit the production pool (feature 010). */
    stage = pass_once(selftest_large_text, sizeof(selftest_large_text),
                      SELFTEST_LARGE_EVENTS, SELFTEST_LARGE_FRAMES, SELFTEST_LARGE_SCALE,
                      &large_len, &res.large_canon_fnv, &res.large_blob_fnv, &res.hw_large);
    res.large_ok = stage == 3 && large_len == SELFTEST_LARGE_CANON_LEN &&
                   res.large_canon_fnv == SELFTEST_LARGE_CANON_FNV &&
                   res.large_blob_fnv == SELFTEST_LARGE_BLOB_FNV && pool_empty();

    /* 5: a song that cannot fit must be refused cleanly — run the PASS song in
     * the undersized pool, then return to the production pool for the repeat. */
    if (bax_mem_use_pool(g_pool_small, sizeof(g_pool_small))) {
        bax_song_t song;
        bax_error_t err;
        bool ok = bax_song_parse((const char *)selftest_pass_text, sizeof(selftest_pass_text),
                                 &song, &err);
        if (ok)
            bax_song_free(&song);
        res.refuse_ok = !ok && err.code == BAX_ERR_OUT_OF_MEMORY && pool_empty();
        if (!bax_mem_use_pool(g_pool, sizeof(g_pool))) {
            feed_in_isr = 0;
            return;
        }
    }

    /* 6: extended SRAM reads back (feature 010). */
    res.ram_ok = ram_stress_ok();

    /* 7: the pool is reusable and the engine is deterministic. */
    stage = pass_once(selftest_pass_text, sizeof(selftest_pass_text),
                      SELFTEST_PASS_EVENTS, SELFTEST_PASS_FRAMES, SELFTEST_PASS_SCALE,
                      &canon_len2, &canon_fnv2, &blob_fnv2, &hw2);
    res.hw_repeat = hw2;
    res.repeat_ok = stage == 3 && canon_len2 == res.canon_len && canon_fnv2 == res.canon_fnv &&
                    blob_fnv2 == res.blob_fnv && hw2 == res.hw_first && pool_empty();

    feed_in_isr = 0;

    /* Stack depth: first word that is no longer the paint pattern. */
    for (p = USTACK_LO; p < USTACK_TOP && *(volatile uint32_t *)p == STACK_PAINT; p++)
        ;
    res.stack_depth = (uint32_t)(uintptr_t)USTACK_TOP - (uint32_t)(uintptr_t)p;
    res.stack_total = (uint32_t)(uintptr_t)USTACK_TOP - (uint32_t)(uintptr_t)USTACK_LO;
}

static int selftest_passed(void)
{
    return res.parse_ok && res.write_ok && res.compile_ok && res.large_ok && res.refuse_ok &&
           res.ram_ok && res.repeat_ok;
}

/* ---- screen ---- */

static void draw_row(uint32_t y, const char *label, int ok)
{
    lcd_rect(0, y, 240, 16, BLK);
    lcd_text(8, y + 3u, label, WHT, BLK);
    lcd_rect(196, y + 2u, 36, 12, ok ? GRN : RED);
}

static void draw_title(void)
{
    lcd_rect(0, 0, 240, 18, BLU);
    lcd_text(8, 4, "BEAT", WHT, BLU);
    lcd_text(160, 4, "010", YEL, BLU);
}

static void draw_running(void)
{
    lcd_rect(0, 0, 240, 240, BLK);
    draw_title();
    lcd_text(8, 26, "ENGINE SELF TEST", CYN, BLK);
    lcd_rect(0, 204, 240, 32, YEL);
    lcd_text(60, 214, "RUNNING", BLK, YEL);
}

static void draw_result(void)
{
    int pass = selftest_passed();
    lcd_rect(0, 22, 240, 182, BLK);
    draw_row(28, "PARSE", res.parse_ok);
    draw_row(44, "WRITE", res.write_ok);
    draw_row(60, "COMPILE", res.compile_ok);
    draw_row(76, "LARGE", res.large_ok);
    draw_row(92, "REFUSE", res.refuse_ok);
    draw_row(108, "RAM", res.ram_ok);
    draw_row(124, "REPEAT", res.repeat_ok);

    /* Peak pool high-water (largest fixture) and user-stack depth: the numbers
     * docs/hardware/checklist-010.md records. */
    lcd_text(8, 148, "POOL", CYN, BLK);
    lcd_number(68, 148, res.hw_large, WHT, BLK);
    lcd_text(150, 148, "OF", CYN, BLK);
    lcd_number(180, 148, res.pool_cap, WHT, BLK);

    lcd_text(8, 166, "STACK", CYN, BLK);
    lcd_number(68, 166, res.stack_depth, WHT, BLK);
    lcd_text(150, 166, "OF", CYN, BLK);
    lcd_number(180, 166, res.stack_total, WHT, BLK);

    lcd_rect(0, 204, 240, 32, pass ? GRN : RED);
    lcd_text(100, 214, pass ? "PASS" : "FAIL", BLK, pass ? GRN : RED);
}

/* ---- OTA hooks (installer can replace this image over USB-MIDI); same as player.c ---- */

static uint8_t flash_ok;
static uint32_t ota_now_ms(void) { return ms; }
static void ota_idle(void) { fm1_wdt_feed(); }
static int ota_in_area(uint32_t off, uint32_t n)
{
    return FL_IN(off, n, OTA_AREA, OTA_AREA + OTA_AREA_LEN);
}
static int ota_erase(uint32_t off)
{
    uint32_t took;
    if (!ota_in_area(off, 0x1000u) || (off & 0xFFFu))
        return -8;
    return fl_erase4k(off, &took);
}
static int ota_prog(uint32_t off, const void *p, uint32_t n)
{
    if (!ota_in_area(off, n))
        return -8;
    return fl_write(off, p, n);
}
static int ota_fread(uint32_t off, void *p, uint32_t n)
{
    uint8_t *d = p;
    while (n) {
        uint32_t k = n > 256u ? 256u : n, f = irq_save();
        int rc = FL_FAR(fl_read_ram)(off, d, k);
        irq_restore(f);
        if (rc)
            return rc;
        off += k;
        d += k;
        n -= k;
    }
    return 0;
}
static void ota_show(uint32_t step, int32_t code)
{
    lcd_rect(0, 220, 240, 12, BLK);
    if (step < 9u)
        lcd_rect(0, 220, step * 26u, 12, CYN);
    else
        lcd_rect(0, 220, 240, 12, code == 1 ? GRN : RED);
}
static void ota_commit(const uint8_t *parm)
{
    guard.pending = 0;
    guard.failed = 0;
    usb_detach();
    fm1_delay_ms(30);
    fm1_enter_update(parm);
}
static void fm1_fault(const fm1_crash_t *c)
{
    (void)c;
    fault_stage = boot_stage;
    lcd_rect(0, 0, 240, 240, RED);
    if (fault_stage < 5u)
        lcd_rect(200u + fault_stage * 8u, 6, 6, 8, WHT);
    for (;;)
        fm1_wdt_feed();
}

static void mark_stage(uint32_t s)
{
    uint32_t i;
    boot_stage = s;
    for (i = 0; i < 5u; i++)
        lcd_rect(200u + i * 8u, 6, 6, 8, i == s ? YEL : i < s ? GRN : DIM);
}

static void app_main(void)
{
    uint32_t i;
    uint32_t want_run = 1;

    lcd_init();
    draw_running();
    fm1_lcd_backlight(1);
    mark_stage(0);
    if (fm1_crash.magic == FM1_CRASH_MAGIC) {
        lcd_rect(200, 228, 24, 10, YEL);
        if (fault_stage < 5u)
            lcd_rect(200u + fault_stage * 8u, 6, 6, 8, RED);
    }

    /* Deterministic rescue: hold PLAY at power-on -> ROM download mode. */
    fm1_input_init();
    for (i = 0; i < 4u; i++)
        fm1_input_scan();
    if (fm1_in.buttons & (1u << BB_BTN_PLAY))
        fm1_enter_uboot();

    /* Flash probe + interrupted-update cleanup. */
    {
        uint32_t f = irq_save();
        uint32_t id = FL_FAR(fl_jedec_ram)();
        flash_ok = (id == 0x856014u || id == 0xB36014u);
        irq_restore(f);
        if (flash_ok)
            ota_boot_cleanup();
    }
    mark_stage(1);

    usb_start();
    mark_stage(2);
    fm1_timer5_start(isr_timer5, 4);
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    mark_stage(3);
    mark_stage(4);

    for (;;) {
        uint32_t now = ms, pressed, released = 0;
        fm1_wdt_feed();
        usb_retry(now);
        if (!boots_ok && now > 2000u) {
            boots_ok = 1;
            guard.pending = 0;
            guard.failed = 0;
        }
        if (usb.uboot_req) {
            usb_detach();
            fm1_enter_uboot();
        }
        ota_service();
        if (usb.ota_req) {
            usb.ota_req = 0;
            if (flash_ok)
                ota_session();
            want_run = 1;
        }

        pressed = fm1_input_edges(&released);
        if (pressed & (1u << BB_BTN_PLAY))
            want_run = 1; /* PLAY re-runs the test */

        if (want_run) {
            want_run = 0;
            draw_running();
            run_selftest();
            draw_result();
        }

        lcd_rect(232, 232, 8, 8, usb.config ? ((now >> 9) & 1u ? GRN : DIM) : RED);
        (void)released;
    }
}

void fm1_cstart(void)
{
    uint32_t *s, *d;
    fm1_time_init();
    fm1_wdt_arm(0x0F);
    if (guard.magic != 0x42423132u) {
        guard.magic = 0x42423132u;
        guard.failed = 0;
        guard.pending = 0;
    }
    if (guard.pending)
        guard.failed++;
    guard.pending = 1;
    if (guard.failed >= 2u) {
        guard.failed = 0;
        guard.pending = 0;
    }
    fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++)
        *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++)
        *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++)
        *d = *s;
    app_main();
    for (;;)
        ;
}
