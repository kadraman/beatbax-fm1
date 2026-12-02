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
 * Song-engine runtime (feature 009): the only allocator and the small
 * libc-free helpers the portable song engine (parse, model, expand, compile,
 * write) is allowed to use. Both the host build and the firmware build compile
 * the same engine sources against this header.
 *
 * Allocator
 * ---------
 * All engine allocations go through bax_malloc / bax_calloc / bax_realloc /
 * bax_free. Two backends, selectable at run time:
 *
 *   - libc (default): wraps malloc/free (host tools and tests).
 *   - pool: a deterministic first-fit allocator over one caller-provided
 *     buffer (the firmware). Allocation order is address order, so the same
 *     input always produces the same layout. Exhaustion returns NULL and the
 *     engine refuses with BAX_ERR_OUT_OF_MEMORY ("song exceeds device memory").
 *
 * Neither backend is ever called from the audio callback.
 *
 * Both backends keep usage counters so memory budgets are measured, not
 * guessed (see tools/engine-mem.c).
 */

#ifndef BAX_RT_H
#define BAX_RT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void *bax_malloc(size_t n);
void *bax_calloc(size_t count, size_t size);
void *bax_realloc(void *p, size_t n);
void bax_free(void *p);

/* Duplicate a NUL-terminated string (allocated with bax_malloc). NULL on OOM. */
char *bax_strdup(const char *s);

/*
 * Switch to the pool backend over [buf, buf+len). The buffer must stay valid
 * for the life of the pool and must be 8-byte aligned. Fails (returns false)
 * if live libc-backend allocations exist or the buffer is unusable. Resets the
 * counters.
 */
bool bax_mem_use_pool(void *buf, size_t len);

/* Switch back to the libc backend. Fails if pool allocations are still live. */
bool bax_mem_use_libc(void);

/* Counters (payload bytes; allocator headers are accounted in capacity only). */
size_t bax_mem_in_use(void);
size_t bax_mem_high_water(void);
void bax_mem_reset_high_water(void);
/* Pool capacity in payload-equivalent bytes (0 for the libc backend). */
size_t bax_mem_capacity(void);
/* Number of live allocations. */
size_t bax_mem_live_blocks(void);

/* Sticky failure flag: true once any allocation has returned NULL since the
 * last clear. Lets multi-step code report BAX_ERR_OUT_OF_MEMORY even when an
 * inner helper only returned NULL. */
bool bax_mem_failed(void);
void bax_mem_clear_failed(void);

#ifdef __cplusplus
}
#endif

#endif /* BAX_RT_H */
