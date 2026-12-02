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
 * Standard-library subset the song engine needs (feature 009).
 *
 * The pinned pi32 toolchain ships no C library headers; the BSP provides only
 * memset/memcpy/memcmp. This header is the single include the engine core uses
 * for everything libc-shaped:
 *
 *   - Hosted build (default): includes the real <string.h>/<ctype.h>/<stdlib.h>.
 *   - Freestanding build (-DBAX_FREESTANDING, used by the firmware and by the
 *     host "shim" test mode): the standard names are macros onto the bax_*
 *     implementations in bax_libc.c, and mem* are declared for the BSP.
 *
 * Formatted output (bax_snprintf / bax_vsnprintf) and decimal parsing are
 * always the bax_* implementations in every mode, so output is byte-identical
 * on host and device. The engine core never includes <stdio.h>.
 *
 * Supported conversions: %s %d %u %c %zu %%.
 */

#ifndef BAX_LIBC_H
#define BAX_LIBC_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

size_t bax_strlen(const char *s);
int bax_strcmp(const char *a, const char *b);
int bax_strncmp(const char *a, const char *b, size_t n);
char *bax_strchr(const char *s, int c);
char *bax_strstr(const char *hay, const char *needle);
char *bax_strncpy(char *dst, const char *src, size_t n);
long bax_strtol(const char *s, char **end, int base); /* base 10 only */
int bax_atoi(const char *s);
int bax_isalnum(int c);
int bax_isalpha(int c);
int bax_isdigit(int c);
int bax_toupper(int c);

int bax_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int bax_snprintf(char *buf, size_t size, const char *fmt, ...);

/*
 * Parse a plain decimal ("[ws][+-]digits[.digits]"; no exponent) and return
 * value * mul as an integer, exactly (no floating point). Stops at the first
 * character that is not part of the number; returns 0 if there is none. At most
 * nine fractional digits are used. `round_half_up` rounds the magnitude at the
 * first discarded digit; otherwise the magnitude is truncated. The sign is
 * applied afterwards (truncation is toward zero).
 */
int64_t bax_decimal_scaled(const char *s, int32_t mul, bool round_half_up);

/*
 * 64-bit unsigned divide with remainder (`rem` may be NULL; d == 0 returns 0).
 * The engine uses this instead of `/` and `%` on 64-bit operands: the pi32
 * toolchain turns those into __divdi3/__udivdi3 calls it cannot link from flash.
 * `mul` in bax_decimal_scaled must be positive.
 */
uint64_t bax_udivmod64(uint64_t n, uint64_t d, uint64_t *rem);

/*
 * Stable merge sort (replaces qsort, whose tie order is unspecified). Allocates
 * n * size bytes of scratch with bax_malloc. Returns false, leaving the array
 * untouched, when that allocation fails.
 */
bool bax_stable_sort(void *base, size_t n, size_t size,
                     int (*cmp)(const void *, const void *));

#ifdef BAX_FREESTANDING
/* Provided by the BSP (felucca-bsp libc.c) or, in host shim mode, the C library. */
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
#define strlen bax_strlen
#define strcmp bax_strcmp
#define strncmp bax_strncmp
#define strchr bax_strchr
#define strstr bax_strstr
#define strncpy bax_strncpy
#define strtol bax_strtol
#define atoi bax_atoi
#define isalnum bax_isalnum
#define isalpha bax_isalpha
#define isdigit bax_isdigit
#define toupper bax_toupper
#else
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#endif

#ifdef __cplusplus
}
#endif

#endif /* BAX_LIBC_H */
