/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 BeatBax FM-1 contributors
 *
 * Deliberately unavailable. The pi32 toolchain has no C library and the engine
 * core must not do stdio. Use bax_snprintf from host/song/bax_libc.h.
 */
#error "<stdio.h> is not available on the FM-1: use bax_libc.h (bax_snprintf)"
