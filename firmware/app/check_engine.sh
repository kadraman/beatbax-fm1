#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Feature 009 (T041): compile-check the shared song engine with the pinned pi32
# toolchain. Every engine core source must compile freestanding (no C library
# headers: compat/ turns <stdio.h>/<stdlib.h>/<ctype.h> into errors) with the
# same warning level the firmware uses. Any compiler warning is a failure.
# Also reports the code size of each object and sizeof() of the engine's large
# structures on the 32-bit target.
#
# Usage: JIELI_TOOLCHAIN=~/.jieli/toolchain sh check_engine.sh
set -e
TC="${JIELI_TOOLCHAIN:?JIELI_TOOLCHAIN must point at the JieLi pi32 toolchain (see firmware/README.md)}"
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$HERE/../.."
OUT="$HERE/build/engine-check"
mkdir -p "$OUT"
rm -f "$OUT"/*.o "$OUT"/*.log "$OUT"/*.s

CFLAGS="-Os -ffunction-sections -fno-builtin -Wall -Wno-unused-function -DBAX_FREESTANDING -DGB_FAR_CALLS"
INC="-I$ROOT/host/render/gameboy -I$ROOT/host/song -I$HERE/compat"

cc_pi32() {
    "$TC/pi32v2/bin/clang" -target pi32v2 "$@"
}

# Sum of the sizes of all .text* sections in an object (decimal bytes).
text_bytes() {
    total=0
    for hex in $("$TC/common/bin/objdump" -h "$1" | awk '$2 ~ /^\.text/ {print $3}'); do
        total=$((total + 0x$hex))
    done
    echo "$total"
}

FAIL=0
TOTAL=0
for src in \
    host/song/bax_rt.c host/song/bax_libc.c host/song/song_model.c host/song/song_parse.c \
    host/song/song_write.c host/render/gameboy/gb_expand.c host/render/gameboy/gb_embed.c \
    host/render/gameboy/gb_note_desc.c host/render/gameboy/gb_peak.c \
    host/render/gameboy/gb_fingerprint.c; do
    name="$(basename "$src" .c)"
    if cc_pi32 $CFLAGS $INC -c "$ROOT/$src" -o "$OUT/$name.o" 2> "$OUT/$name.log" && [ ! -s "$OUT/$name.log" ]; then
        # The toolchain ships no compiler runtime reachable from flash: 64-bit
        # divide/modulo (__divdi3, __udivdi3, __moddi3, __umoddi3) must not appear.
        helpers="$("$TC/common/bin/objdump" -t "$OUT/$name.o" | awk '$0 ~ /UND/ && $NF ~ /^__.*di3$/ {print $NF}' | sort -u | tr '\n' ' ')"
        if [ -n "$helpers" ]; then
            printf 'FAIL  %s needs compiler runtime helper(s): %s\n' "$src" "$helpers"
            FAIL=1
            continue
        fi
        bytes="$(text_bytes "$OUT/$name.o")"
        TOTAL=$((TOTAL + bytes))
        printf 'ok    %-36s %6d bytes of code\n' "$src" "$bytes"
    else
        printf 'FAIL  %s\n' "$src"
        sed 's/^/      /' "$OUT/$name.log"
        FAIL=1
    fi
done

# sizeof() probe: compile the constants to assembly and read the .long values.
cat > "$OUT/sizes.c" <<'EOF'
#include "song_model.h"
#include "gb_expand.h"
#include "gb_stream.h"
#define SIZE(type) const unsigned int sz_##type = sizeof(type)
SIZE(bax_song_t);
SIZE(bax_pattern_t);
SIZE(bax_pat_token_t);
SIZE(bax_instrument_t);
SIZE(bax_effect_t);
SIZE(bax_sequence_t);
SIZE(bax_seq_item_t);
SIZE(gb_resolved_event_t);
SIZE(gb_song_event_t);
SIZE(gb_song_inst_t);
SIZE(gb_stream_t);
EOF
if cc_pi32 $CFLAGS $INC -S "$OUT/sizes.c" -o "$OUT/sizes.s" 2> "$OUT/sizes.log"; then
    echo "sizeof on pi32v2:"
    awk '/^sz_[A-Za-z_]+:/ {name=$1; sub(":","",name); sub("sz_","",name); want=1; next}
         want && /\.(long|word|4byte|int)/ {printf "  %-24s %s\n", name, $2; want=0}' "$OUT/sizes.s"
else
    echo "sizeof probe failed"; sed 's/^/      /' "$OUT/sizes.log"; FAIL=1
fi

if [ "$FAIL" -ne 0 ]; then
    echo "engine check: FAILED"
    exit 1
fi
echo "engine check: all engine core sources compile warning-free for pi32v2 (total code $TOTAL bytes at -Os)"
