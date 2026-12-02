/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 BeatBax FM-1 contributors
 *
 * Deliberately unavailable. The pi32 toolchain has no C library. The song engine
 * allocates through host/song/bax_rt.h and uses host/song/bax_libc.h for
 * everything libc-shaped; include those instead.
 */
#error "<stdlib.h> is not available on the FM-1: use bax_rt.h / bax_libc.h"
