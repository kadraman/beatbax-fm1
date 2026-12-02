/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 BeatBax FM-1 contributors
 *
 * Minimal <string.h> for the JieLi pi32 build. The toolchain ships no <string.h>;
 * the implementations live in felucca-bsp's libc.c (memset/memcpy/memcmp), which
 * player.c includes. Signatures match libc.c exactly (`size_t` is `unsigned` on
 * this 32-bit target). Everything else the song engine needs comes from
 * host/song/bax_libc.h (compiled with -DBAX_FREESTANDING), never from here.
 *
 * Host builds normally use the real <string.h>; the engine "shim" test mode
 * (make test-engine) puts this directory first on the include path to prove the
 * engine core needs nothing more.
 */
#ifndef BAX_FW_STRING_H
#define BAX_FW_STRING_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* BAX_FW_STRING_H */
