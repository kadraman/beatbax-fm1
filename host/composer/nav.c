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

#include "nav.h"

static const char *const k_page_names[PG_COUNT] = {
    "SONG", "PATTERN", "SEQUENCE", "INSTRUMENT", "MIX",
    "INSTRUMENTS", "ENVELOPE", "VIBRATO", "EFFECTS", "ARPEGGIO", "SCALE", "SETTINGS"
};

void nav_init(nav_t *nav) {
    nav->screen = SCREEN_SONG;
    nav->detail = NAV_NO_DETAIL;
    nav->home_down = 0;
    nav->help = 0;
    nav->home_down_at = 0;
}

page_t nav_page(const nav_t *nav) {
    if (nav->detail != NAV_NO_DETAIL) return (page_t)nav->detail;
    return (page_t)nav->screen;
}

void nav_seq(nav_t *nav) {
    nav->screen = (uint8_t)((nav->screen + 1) % SCREEN_COUNT);
    nav->detail = NAV_NO_DETAIL;
}

void nav_goto(nav_t *nav, screen_t screen) {
    if ((unsigned)screen >= (unsigned)SCREEN_COUNT) return;
    nav->screen = (uint8_t)screen;
    nav->detail = NAV_NO_DETAIL;
}

void nav_open(nav_t *nav, page_t page) {
    if ((unsigned)page < (unsigned)SCREEN_COUNT || (unsigned)page >= (unsigned)PG_COUNT) return;
    nav->detail = (uint8_t)page;
}

nav_result_t nav_back(nav_t *nav) {
    if (nav->detail != NAV_NO_DETAIL) {
        nav->detail = NAV_NO_DETAIL;
        return NAV_RESULT_BACKED;
    }
    if (nav->screen != SCREEN_SONG) {
        nav->screen = SCREEN_SONG;
        return NAV_RESULT_BACKED;
    }
    return NAV_RESULT_AT_HOME;
}

void nav_home_press(nav_t *nav, uint32_t now_ms) {
    if (nav->home_down) return; /* ignore auto-repeat / bounce */
    nav->home_down = 1;
    nav->home_down_at = now_ms;
}

nav_result_t nav_home_release(nav_t *nav, uint32_t now_ms) {
    (void)now_ms;
    if (!nav->home_down) return NAV_RESULT_NONE;
    nav->home_down = 0;
    if (nav->help) {
        nav->help = 0;
        return NAV_RESULT_HELP_END;
    }
    return nav_back(nav);
}

int nav_tick(nav_t *nav, uint32_t now_ms) {
    if (nav->home_down && !nav->help && (uint32_t)(now_ms - nav->home_down_at) >= NAV_HELP_HOLD_MS) {
        nav->help = 1;
        return 1;
    }
    return 0;
}

const char *nav_page_name(page_t page) {
    if ((unsigned)page >= (unsigned)PG_COUNT) return "?";
    return k_page_names[page];
}

const char *nav_screen_name(screen_t screen) {
    if ((unsigned)screen >= (unsigned)SCREEN_COUNT) return "?";
    return k_page_names[screen];
}
