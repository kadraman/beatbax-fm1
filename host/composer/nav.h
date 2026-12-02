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
 * Composer navigation state machine (feature 005, decision D1).
 *
 *   - Song is home. SEQ cycles Song -> Pattern -> Chain -> Instrument -> Mix -> Song.
 *   - The parameter buttons (PRESETS, ENV, LFO, FX, ARP, SCL, GLO) open a detail
 *     page on top of the current screen.
 *   - HOME backs out one level: detail page -> its screen -> Song. On Song it
 *     does nothing (reported to the caller so the UI can say so).
 *   - Holding HOME for NAV_HELP_HOLD_MS shows the help card for the current
 *     page while HOME stays down. Releasing it hides the card and does not
 *     also back out.
 *
 * Pure state: no LCD, no input hardware, no allocation.
 */

#ifndef BAX_COMPOSER_NAV_H
#define BAX_COMPOSER_NAV_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SCREEN_SONG = 0,
    SCREEN_PATTERN,
    SCREEN_CHAIN,
    SCREEN_INSTRUMENT,
    SCREEN_MIX,
    SCREEN_COUNT
} screen_t;

/* Pages. The first SCREEN_COUNT values are the screens' main pages (page ==
 * screen); the rest are detail pages opened by the parameter buttons. */
typedef enum {
    PG_SONG = 0,
    PG_PATTERN,
    PG_CHAIN,
    PG_INSTRUMENT,
    PG_MIX,
    PG_INST_LIST, /* PRESETS: instrument list */
    PG_ENV,       /* ENV: envelope page (wave drawing on a wave instrument) */
    PG_LFO,       /* LFO: vibrato effect page */
    PG_FX,        /* FX: named-effect picker */
    PG_ARP,       /* ARP: arpeggio effect page */
    PG_SCALE,     /* SCL: song scale root/mode page */
    PG_GLOBAL,    /* GLO: song-level page (tempo, steps per bar) */
    PG_COUNT
} page_t;

#define NAV_NO_DETAIL 0xFF
#define NAV_HELP_HOLD_MS 600u

typedef enum {
    NAV_RESULT_NONE = 0,
    NAV_RESULT_BACKED,   /* HOME went back one level */
    NAV_RESULT_AT_HOME,  /* HOME on the Song screen: nowhere to go */
    NAV_RESULT_HELP_END  /* HOME released after the help card was shown */
} nav_result_t;

typedef struct {
    uint8_t screen;      /* screen_t */
    uint8_t detail;      /* page_t, or NAV_NO_DETAIL */
    uint8_t home_down;
    uint8_t help;        /* help card visible */
    uint32_t home_down_at;
} nav_t;

void nav_init(nav_t *nav);

/* The page currently shown (a detail page if one is open, else the screen's main page). */
page_t nav_page(const nav_t *nav);

/* SEQ: next screen, closing any detail page. */
void nav_seq(nav_t *nav);

/* Jump straight to a screen's main page. */
void nav_goto(nav_t *nav, screen_t screen);

/* Open a detail page (page must be >= SCREEN_COUNT). */
void nav_open(nav_t *nav, page_t page);

/* Back out one level. Returns NAV_RESULT_BACKED or NAV_RESULT_AT_HOME. */
nav_result_t nav_back(nav_t *nav);

/* HOME handling. press/release are edges; tick must be called regularly (any
 * rate faster than NAV_HELP_HOLD_MS) while HOME may be held. */
void nav_home_press(nav_t *nav, uint32_t now_ms);
nav_result_t nav_home_release(nav_t *nav, uint32_t now_ms);
/* Returns 1 on the tick that makes the help card appear. */
int nav_tick(nav_t *nav, uint32_t now_ms);

const char *nav_page_name(page_t page);
const char *nav_screen_name(screen_t screen);

#ifdef __cplusplus
}
#endif

#endif /* BAX_COMPOSER_NAV_H */
