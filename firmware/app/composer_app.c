/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 BeatBax FM-1 contributors
 *
 * Feature 005 graphical composer for the M-VAVE FM-1.
 *
 * This file is the hardware shell around the portable composer core
 * (host/composer): it feeds the panel's buttons, encoders, note keys and MASTER
 * pot in as events, draws the screens the core renders (firmware/app/ui/gfx.c),
 * and turns the song model into sound with the feature 009 engine (compile the
 * model to a blob, stream the blob in the audio callback).
 *
 * Threads of control (single-writer rule, specs/global/audio.md):
 *   - audio callback (ALNK0 IRQ): renders into the DMA half buffer. It is the only
 *     writer of `g_stream` while the transport runs and of the audition note. No flash,
 *     no panel, no USB wait, no allocation inside it.
 *   - main loop: input, screens, compile. Before it touches `g_stream` or frees the
 *     blob it raises `rt_busy`; the callback then outputs silence and touches nothing.
 *     The callback runs at a higher priority than the main loop, so it is never
 *     half-way through a block when the main loop resumes.
 *   - timer IRQ: scans the panel, ticks the millisecond clock, polls USB.
 *
 * Not in this feature: SAVE (006) and REC (007) are labelled stubs on the core's
 * side. A new song starts empty (edit_new_song); loading and saving songs is 006.
 *
 * Hold PLAY at power-on for the ROM download rescue mode (same as the other images).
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
#include "fm1_adc.h"
#include "fm1_lcd_hw.h"
#include "fm1_audio.h"
#include "fm1_flash.h"
#include "libc.c"
#include "usb.c"
#include "ota.c"

#include "bax_rt.h"
#include "edit.h"
#include "gb_embed.h"
#include "gb_note_desc.h"
#include "gb_stream.h"
#include "song_model.h"
#include "song_parse.h"

#include "composer.h"
#include "controls.h"
#include "screens.h"
#include "solo.h"
#include "ui/gfx.h"

#include "master_taper.h"
#include "composer_song.h"

extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _rt_start[], _rt_end[], _rt_load[];
extern void isr_timer5(void);
extern void isr_alnk0(void);

#define FRAMES_PER_HALF 128u
#define SAMPLES_PER_HALF (FRAMES_PER_HALF * 2u) /* L,R int32 */
#define AUDIO_HALVES 2u
#define DEVICE_RATE 44118u

/* Production engine pool (feature 010): 224 KB fits grassland_dash (and the
 * largest tracked fixture) within the 432 KB RAM region extended by app.ld. */
#ifndef BAX_POOL_BYTES
#define BAX_POOL_BYTES (224u * 1024u)
#endif
static uint8_t g_pool[BAX_POOL_BYTES] __attribute__((aligned(8)));

/* The audition note rings for at most this long; a key release fades it out. */
#define AUD_MAX_MS 4000u
#define AUD_FADE_ONE 1024 /* Q10 gain; one step per sample: ~23 ms fade-out */

static volatile uint32_t ms;
static volatile uint32_t feed_in_isr;     /* set while a long compile runs */
static volatile uint32_t rt_busy;         /* main loop owns g_stream / the blob: callback is silent */
static volatile int32_t master_q15 = 32767;
#ifdef GB_DEBUG_CAPTURE
static volatile uint32_t dbg_max_ticks; /* worst-case composer_fill cost, in ticks (24 ticks/us) */

/* Write "MAX nnn US" (decimal n) into buf without pulling in bax_libc.h
 * (its memset/memcpy/memcmp declarations clash with the BSP's libc.c). */
static void fmt_max_us(char *buf, size_t cap, uint32_t us) {
    char tmp[10];
    uint32_t n = 0, i = 0;
    do { tmp[n++] = (char)('0' + (us % 10u)); us /= 10u; } while (us && n < 10u);
    if (cap > 4) { buf[i++] = 'M'; buf[i++] = 'A'; buf[i++] = 'X'; buf[i++] = ' '; }
    while (n && i + 1 < cap) buf[i++] = tmp[--n];
    if (i + 3 < cap) { buf[i++] = ' '; buf[i++] = 'U'; buf[i++] = 'S'; }
    buf[i] = '\0';
}
#endif

static int32_t audio_buf[SAMPLES_PER_HALF * AUDIO_HALVES] __attribute__((aligned(8)));

static gb_stream_t g_stream; /* owned by the audio callback while playing */
static gb_song_blob_t g_blob;
static uint8_t blob_ok;      /* g_blob holds a compiled blob */
static uint8_t blob_dirty;   /* the model changed since g_blob was built */

/* Audition note (a key struck on an instrument page): prepared by the main loop, run by the callback. */
static gb_note_desc_t aud_desc;
static gb_note_t aud_note;
static gb_channel_state_t aud_chan;
static volatile uint32_t aud_on_pending, aud_off_pending;
static volatile int32_t aud_midi;
static volatile uint32_t aud_channel;
static uint8_t aud_active;
static int32_t aud_gain;
static uint8_t aud_releasing;

static bax_song_t g_song;
static solo_song_t g_solo;   /* one-pattern view for "PLAY: THIS PATTERN" */
static int g_blob_solo;      /* the blob in g_blob was built from g_solo */
static int g_solo_loop;      /* repeat the soloed pattern until PLAY stops it */
static composer_t g_comp;
/* Feature 005 D9: a full 240x240 RGB565 framebuffer + canvas (115 KB in .bss,
 * within the 432 KB RAM region from feature 010). Only dirty rectangles are
 * sent to the panel. */
static uint16_t g_fb[CANVAS_W * CANVAS_H];
static canvas_t g_canvas;

static uint32_t boots_ok;
static uint32_t boot_stage;
static struct {
    uint32_t magic, pending, failed;
} guard __attribute__((section(".noinit")));
static uint32_t fault_stage __attribute__((section(".noinit")));

enum { BB_BTN_PLAY = 12 };

/* Physical encoder id -> logical role (ctl_encoder_t). T034: the FM-1 wires its
 * seven encoders so the KNOB1-KNOB4 row (right of the screen) is ids 2-5,
 * SELECT/ALGORITHM (left) are ids 0-1, and PRESETS (left) is id 6. Remap so the
 * KNOB1-KNOB4 knobs are the K1-K4 parameter knobs shown on screen. */
static const int8_t enc_map[FM1_NENC] = {
    ENC_CURSOR, /* 0 = SELECT */
    ENC_PAGE,   /* 1 = ALGORITHM */
    ENC_K1,     /* 2 = KNOB1 */
    ENC_K2,     /* 3 = KNOB2 */
    ENC_K3,     /* 4 = KNOB3 */
    ENC_K4,     /* 5 = KNOB4 */
    ENC_FINE,   /* 6 = PRESETS */
};

/* ---- audio callback: SRAM fill only; no flash, panel or USB wait ---- */

static RAMFN void composer_fill(int32_t *dst, uint32_t frames)
{
    gb_sample_t mono[GB_STREAM_MAX_BLOCK];
    int32_t gain = master_q15;
    uint32_t i;
#ifdef GB_DEBUG_CAPTURE
    uint32_t t0 = fm1_ticks();
#endif

    if (rt_busy) {
        for (i = 0; i < frames * 2u; i++)
            dst[i] = 0;
        return;
    }

    gb_stream_render_block(&g_stream, mono, frames);

    if (aud_on_pending) {
        aud_on_pending = 0;
        gb_channel_state_init(&aud_chan);
        gb_note_begin_desc(&aud_note, &aud_desc, (int)aud_midi, (AUD_MAX_MS * DEVICE_RATE) / 1000u,
                           DEVICE_RATE, -1, &aud_chan, (int)aud_channel, false, false, 0);
        aud_active = 1;
        aud_releasing = 0;
        aud_gain = AUD_FADE_ONE;
    }
    if (aud_off_pending) {
        aud_off_pending = 0;
        aud_releasing = 1;
    }
    if (aud_active) {
        gb_sample_t tmp[GB_STREAM_MAX_BLOCK];
        uint32_t left = aud_note.len > aud_note.pos ? aud_note.len - aud_note.pos : 0;
        uint32_t n = frames < left ? frames : left;
        gb_note_step(&aud_note, tmp, n);
        for (i = 0; i < n; i++) {
            int32_t a = ((int32_t)tmp[i] * aud_gain) >> 11; /* half level, times the fade */
            int32_t m = (int32_t)mono[i] + a;
            if (m > 32767)
                m = 32767;
            if (m < -32768)
                m = -32768;
            mono[i] = (gb_sample_t)m;
            if (aud_releasing && aud_gain > 0)
                aud_gain--;
        }
        if (n < frames || aud_note.pos >= aud_note.len || (aud_releasing && aud_gain <= 0))
            aud_active = 0;
    }

    for (i = 0; i < frames; i++) {
        int32_t s = (int32_t)mono[i] * 256; /* Q15 -> Q23 */
        s = (int32_t)(((int64_t)s * gain) >> 15);
        dst[i * 2u] = s;
        dst[i * 2u + 1u] = s;
    }
#ifdef GB_DEBUG_CAPTURE
    {
        uint32_t dt = (uint32_t)(fm1_ticks() - t0);
        if (dt > dbg_max_ticks)
            dbg_max_ticks = dt;
    }
#endif
}

void fm1_alnk0_irq(void)
{
    uint8_t p = fm1_audio_pending();
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half();
        FL_FAR(composer_fill)(audio_buf + half * SAMPLES_PER_HALF, FRAMES_PER_HALF);
        fm1_audio_ack_half();
    }
}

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

/* ---- OTA hooks (installer can replace this image over USB-MIDI); same as player.c ---- */

#define C565_BLACK 0x0000u
#define C565_CYAN 0x07FFu
#define C565_GREEN 0x07E0u
#define C565_RED 0xF800u
#define C565_WHITE 0xFFFFu
#define C565_YELLOW 0xFFE0u
#define C565_DIM 0x2104u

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
    gfx_rect(0, 220, 240, 12, C565_BLACK);
    if (step < 9u)
        gfx_rect(0, 220, step * 26u, 12, C565_CYAN);
    else
        gfx_rect(0, 220, 240, 12, code == 1 ? C565_GREEN : C565_RED);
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
    gfx_rect(0, 0, 240, 240, C565_RED);
    if (fault_stage < 5u)
        gfx_rect(200u + fault_stage * 8u, 6, 6, 8, C565_WHITE);
    for (;;)
        fm1_wdt_feed();
}

static void mark_stage(uint32_t s)
{
    uint32_t i;
    boot_stage = s;
    for (i = 0; i < 5u; i++)
        gfx_rect(200u + i * 8u, 6, 6, 8, i == s ? C565_YELLOW : i < s ? C565_GREEN : C565_DIM);
}

/* ---- screens ---- */

static void draw_now(uint32_t now)
{
    screens_render_canvas(&g_comp, &g_canvas, now);
    gfx_present_canvas(&g_canvas);
    g_comp.redraw = 0;
}

/* ---- transport and compile ---- */

static void compile_failed(const char *reason)
{
    composer_message(&g_comp, reason);
}

/* The instrument a soloed pattern should sound with when its channel has none:
 * the channel default, else the instrument page's selection, else the first
 * instrument in the song. */
static const char *solo_inst_name(void)
{
    int ch = g_comp.channel;
    const bax_instrument_t *in = NULL;
    if (ch >= 0 && ch < BAX_MAX_CHANNELS && g_song.channels[ch].default_inst[0])
        in = bax_song_find_instrument(&g_song, g_song.channels[ch].default_inst);
    if (!in && g_comp.inst >= 0 && (size_t)g_comp.inst < g_song.instrument_count)
        in = &g_song.instruments[g_comp.inst];
    if (!in && g_song.instrument_count > 0)
        in = &g_song.instruments[0];
    return in ? in->name : "";
}

/* Compile the model into g_blob. Returns 1 on success. The callback is silent while this
 * runs (a long song takes seconds), and the watchdog is fed from the timer IRQ.
 * "PLAY: THIS PATTERN" compiles a one-pattern view instead of the whole song. */
static int compile_song(uint32_t now)
{
    char errbuf[96];
    int v;
    const bax_song_t *target = &g_song;
    int solo = 0;

    if (composer_pattern_solo(&g_comp) && g_comp.pat >= 0 &&
        solo_song_build(&g_song, (size_t)g_comp.pat, g_comp.channel, solo_inst_name(), &g_solo)) {
        target = &g_solo.view;
        solo = 1;
    }

    composer_message(&g_comp, solo ? "COMPILING PATTERN..." : "COMPILING...");
    draw_now(now);

    rt_busy = 1;
    __asm__ volatile("" ::: "memory");
    FL_FAR(gb_stream_init)(&g_stream, (const gb_song_blob_t *)0);
    if (blob_ok) {
        gb_blob_free(&g_blob);
        blob_ok = 0;
    }
    feed_in_isr = 1;
    if (!gb_blob_build(target, DEVICE_RATE, &g_blob, errbuf, sizeof(errbuf))) {
        feed_in_isr = 0;
        rt_busy = 0;
        compile_failed(errbuf[0] ? errbuf : "CANNOT COMPILE");
        return 0;
    }
    feed_in_isr = 0;
    v = gb_stream_validate(&g_blob);
    if (v) {
        gb_blob_free(&g_blob);
        rt_busy = 0;
        switch (v) {
        case 5: compile_failed("NOTHING TO PLAY: NO NOTES"); break;
        case 6: compile_failed("TOO MANY OVERLAPPING NOTES"); break;
        default: compile_failed("COMPILED SONG REJECTED"); break;
        }
        return 0;
    }
    blob_ok = 1;
    blob_dirty = 0;
    g_blob_solo = solo;
    FL_FAR(gb_stream_init)(&g_stream, &g_blob);
    g_stream.chan_mask = composer_audible_mask(&g_comp);
    rt_busy = 0;
    composer_message(&g_comp, "READY");
    return 1;
}

static void transport_toggle(uint32_t now)
{
    int want_solo = composer_pattern_solo(&g_comp) ? 1 : 0;
    if (g_stream.playing) {
        g_solo_loop = 0;
        rt_busy = 1;
        __asm__ volatile("" ::: "memory");
        FL_FAR(gb_stream_stop)(&g_stream);
        rt_busy = 0;
        return;
    }
    /* A change of scope (song <-> one pattern) needs a fresh compile. */
    if (!blob_ok || blob_dirty || g_blob_solo != want_solo) {
        if (!compile_song(now))
            return;
    }
    g_solo_loop = want_solo;
    rt_busy = 1;
    __asm__ volatile("" ::: "memory");
    g_stream.chan_mask = composer_audible_mask(&g_comp);
    FL_FAR(gb_stream_play)(&g_stream);
    rt_busy = 0;
}

static void audition_start(void)
{
    const bax_instrument_t *in;
    int idx = g_comp.audition_inst;
    if (idx < 0 || (size_t)idx >= g_song.instrument_count)
        return;
    in = &g_song.instruments[idx];
    gb_note_desc_from_song(&aud_desc, &g_song, in, (const char *)0);
    aud_midi = g_comp.audition_midi;
    aud_channel = (aud_desc.voice >= BAX_VOICE_PULSE1 && aud_desc.voice <= BAX_VOICE_NOISE)
                      ? (uint32_t)(aud_desc.voice - BAX_VOICE_PULSE1)
                      : 0u;
    __asm__ volatile("" ::: "memory");
    aud_on_pending = 1;
}

/* ---- main ---- */

static int raw_button_for(ctl_button_t b)
{
    int i;
    for (i = 0; i < CTL_RAW_BUTTONS; i++)
        if (ctl_button_from_raw(i) == b)
            return i;
    return -1;
}

static void app_main(void)
{
    uint32_t i, last_draw = 0, last_knob = 0, notes_prev = 0;
    int raw_edit = raw_button_for(BTN_EDIT);
    int recovered = 0;

    for (i = 0; i < SAMPLES_PER_HALF * AUDIO_HALVES; i++)
        audio_buf[i] = 0;

    /* Boot order contract (see docs/hardware/status-001.md). */
    gfx_init();
    fm1_lcd_backlight(1);
    mark_stage(0);
    if (fm1_crash.magic == FM1_CRASH_MAGIC)
        recovered = 1;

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

    /* The engine allocator and the starting song (a cut-down Tutorial Groove,
     * feature 005). */
    bax_song_init(&g_song);
    if (!bax_mem_use_pool(g_pool, sizeof(g_pool)))
        fm1_fault((const fm1_crash_t *)0);
    {
        bax_error_t err;
        if (!bax_song_parse((const char *)composer_start_song, sizeof(composer_start_song),
                            &g_song, &err)) {
            /* Fall back to a blank song if the embedded song cannot parse. */
            bax_song_free(&g_song);
            bax_song_init(&g_song);
            if (edit_new_song(&g_song) != EDIT_OK)
                fm1_fault((const fm1_crash_t *)0);
        }
    }
    composer_init(&g_comp, &g_song);
    if (recovered)
        composer_message(&g_comp, "RECOVERED FROM A FAULT");

    fm1_adc_init();
    usb_start();
    mark_stage(2);
    fm1_timer5_start(isr_timer5, 4);
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    fm1_audio_init(audio_buf, SAMPLES_PER_HALF, isr_alnk0, 3);
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    mark_stage(3);
    mark_stage(4);

    canvas_init(&g_canvas, g_fb, 0);
    draw_now(ms);

    for (;;) {
        uint32_t now = ms, pressed, released = 0, notes, ev;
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
            gfx_invalidate();
            g_comp.redraw |= CW_ALL;
        }

        /* Buttons: every raw id goes to the core, which maps it or says "unused here". */
        pressed = fm1_input_edges(&released);
        for (i = 0; i < CTL_RAW_BUTTONS; i++) {
            if (pressed & (1u << i))
                composer_raw_button(&g_comp, (int)i, 1, now);
            if (released & (1u << i))
                composer_raw_button(&g_comp, (int)i, 0, now);
        }

        /* Encoders 0-6, remapped to logical roles (see enc_map above). */
        for (i = 0; i < FM1_NENC; i++) {
            int32_t steps = fm1_enc_take(i);
            if (steps)
                composer_encoder(&g_comp, (ctl_encoder_t)enc_map[i], (int)steps);
        }

        /* Note keys: press and release edges of the debounced state. */
        notes = fm1_in.notes;
        if (notes != notes_prev) {
            uint32_t changed = notes ^ notes_prev;
            for (i = 0; i < CTL_NOTE_KEYS; i++) {
                if (changed & (1u << i))
                    composer_note_key(&g_comp, (int)i, (notes >> i) & 1u);
            }
            notes_prev = notes;
        }

        /* MASTER pot. */
        if (now - last_knob >= 40u) {
            int32_t knob = fm1_adc_read(FM1_ADC_MASTER);
            last_knob = now;
            if (knob < 0)
                knob = 0;
            if (knob > 1023)
                knob = 1023;
            master_q15 = (int32_t)master_taper[(uint32_t)knob >> 3];
            composer_set_master(&g_comp, (uint8_t)((uint32_t)knob >> 2));
        }

        composer_tick(&g_comp, now);

        ev = composer_take_events(&g_comp);
        if (ev & CEV_MODEL_CHANGED)
            blob_dirty = 1;
        if (ev & CEV_SONG_RESET) {
            /* The model was replaced (NEW SONG): stop and drop the old blob. */
            rt_busy = 1;
            __asm__ volatile("" ::: "memory");
            FL_FAR(gb_stream_stop)(&g_stream);
            rt_busy = 0;
            if (blob_ok) {
                gb_blob_free(&g_blob);
                blob_ok = 0;
            }
            blob_dirty = 1;
            aud_off_pending = 1;
        }
        if (ev & CEV_MIX_CHANGED)
            g_stream.chan_mask = composer_audible_mask(&g_comp); /* one byte store; applies at the next block */
        if (ev & CEV_AUDITION_ON)
            audition_start();
        if (ev & CEV_AUDITION_OFF)
            aud_off_pending = 1;
        if (ev & CEV_PLAY_TOGGLE)
            transport_toggle(now);

        /* A soloed pattern repeats until PLAY stops it. gb_stream clears `playing`
           at the end but leaves `frame` at the last block, while an explicit stop
           rewinds it to 0 — so this only restarts a pattern that ran to the end. */
        if (g_solo_loop && blob_ok && !g_stream.playing && g_blob.total_frames > 0 &&
            g_stream.frame >= g_blob.total_frames) {
            rt_busy = 1;
            __asm__ volatile("" ::: "memory");
            FL_FAR(gb_stream_play)(&g_stream);
            rt_busy = 0;
        }

        /* Transport and playhead for the Song screen and the title bar. */
        composer_set_playing(&g_comp, g_stream.playing);
        composer_set_playhead(&g_comp, g_stream.playing ? (uint32_t)g_stream.frame : 0u,
                              blob_ok ? g_blob.total_frames : 0u);

#ifdef GB_DEBUG_CAPTURE
        {
            static uint32_t shown_max = ~0u;
            uint32_t max_us = dbg_max_ticks / FM1_TICKS_PER_US;
            if (max_us != shown_max) {
                shown_max = max_us;
                fmt_max_us(g_comp.status, sizeof(g_comp.status), max_us);
            }
        }
#endif

        if (g_comp.redraw || now - last_draw >= 50u) {
            last_draw = now;
            draw_now(now);
        }

        /* LEDs: a lit button while held; PLAY while the transport runs; EDIT while held. */
        for (i = 0; i < CTL_RAW_BUTTONS; i++) {
            int on = (int)((fm1_in.buttons >> i) & 1u);
            if (i == BB_BTN_PLAY && g_stream.playing)
                on = 1;
            if ((int)i == raw_edit && g_comp.edit_down)
                on = 1;
            fm1_led_key(i, on);
        }
        for (i = 0; i < CTL_NOTE_KEYS; i++)
            fm1_led_key(14u + i, (int)((fm1_in.notes >> i) & 1u));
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
