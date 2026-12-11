#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Build BeatBax FM-1 feature 004 device player firmware.
#
# Prerequisites:
#   export JIELI_TOOLCHAIN=/path/to/jieli/toolchain   # pi32v2 clang + ld + objcopy
#   # Optional for packaging (see ../README.md):
#   export AC79_SDK=/path/to/fw-AC79_AIoT_SDK
#
# Usage: build.sh [app|player|selftest]      (`composer` is kept as an alias for `app`)
#   app      (default)  product image, the graphical composer -> build/beatbax-fm1.bin
#   player              device player                         -> build/beatbax-fm1-player.bin
#   selftest            engine self-test                      -> build/beatbax-fm1-selftest.bin
#                       (BAX_POOL_BYTES=n sets the engine pool; default in composer_app.c)
set -e
IMAGE="${1:-app}"
TC="${JIELI_TOOLCHAIN:?JIELI_TOOLCHAIN must point at the JieLi pi32 toolchain (see firmware/README.md)}"
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$HERE/../.."
BSP="$HERE/../third_party/felucca-bsp"
OUT="$HERE/build"
case "$IMAGE" in
    app|composer) IMAGE=app ; NAME=beatbax-fm1 ;;
    player)   NAME=beatbax-fm1-player ;;
    selftest) NAME=beatbax-fm1-selftest ;;
    *) echo "usage: build.sh [app|player|selftest]" >&2; exit 2 ;;
esac

if [ ! -f "$BSP/chip/crt0.S" ]; then
    echo "error: felucca-bsp missing at $BSP — run: git submodule update --init firmware/third_party/felucca-bsp" >&2
    exit 1
fi

mkdir -p "$OUT"
rm -f "$OUT"/*.o 2>/dev/null || true
find "$OUT" -maxdepth 1 -type f ! -path "$OUT/known-good/*" -delete 2>/dev/null || true

CFLAGS="-Os -ffunction-sections -fno-builtin -Wall -Wno-unused-function"
# Shared fixed-point renderer (host/render/gameboy) + compiled song blob.
# `compat/` provides the minimal <string.h> shim (the pi32 toolchain has none).
RENDER_INC="-I$ROOT/host/render/gameboy -I$ROOT/host/song -I$HERE -I$HERE/compat"
# Place the renderer call graph in SRAM (.ram_text): the pi32 `call` range cannot
# span the SRAM<->XIP gap, so hot functions must be co-resident with the callback.
GB_RAMFN_DEF='__attribute__((section(".ram_text"),noinline,used))'
# On-device callback-budget readout (checklist-004 row 11): build with
#   GB_DEBUG_CAPTURE=1 sh build.sh
DEBUG_DEF=""
if [ "${GB_DEBUG_CAPTURE:-0}" = "1" ]; then
    DEBUG_DEF="-DGB_DEBUG_CAPTURE"
fi

cc_pi32() {
    "$TC/pi32v2/bin/clang" -target pi32v2 "$@"
}

cc_pi32 -c "$BSP/chip/crt0.S" -o "$OUT/crt0.o"
cc_pi32 -c "$BSP/chip/fm1_vec.S" -o "$OUT/vec.o"
cc_pi32 -c "$BSP/chip/fm1_isr.S" -o "$OUT/isr.o"
if [ "$IMAGE" = "player" ]; then
    cc_pi32 $CFLAGS $DEBUG_DEF -I"$BSP/chip" -I"$BSP/boards/fm1" $RENDER_INC -c "$HERE/player.c" -o "$OUT/player.o"
    APP_OBJ="$OUT/player.o"
    ENGINE_OBJS=""
else
    # Feature 009: the song engine (parse/write/compile/peak) runs from flash (XIP);
    # only the renderer stays in SRAM. -DBAX_FREESTANDING routes the engine's libc
    # needs through bax_libc (the pi32 toolchain has no C library).
    ENG_CFLAGS="$CFLAGS $DEBUG_DEF -DBAX_FREESTANDING -DGB_FAR_CALLS"
    COMPOSER_INC="-I$ROOT/host/composer -I$HERE/ui"
    POOL_DEF=""
    if [ -n "${BAX_POOL_BYTES:-}" ]; then
        POOL_DEF="-DBAX_POOL_BYTES=$BAX_POOL_BYTES"
    fi
    ENGINE_OBJS=""
    if [ "$IMAGE" = "app" ]; then
        # Feature 005: the composer core (host/composer, portable C), the panel graphics
        # (ui/gfx.c) and the app shell (composer_app.c) on top of the 009 engine.
        cc_pi32 $ENG_CFLAGS $POOL_DEF -I"$BSP/chip" -I"$BSP/boards/fm1" $RENDER_INC $COMPOSER_INC \
            -c "$HERE/composer_app.c" -o "$OUT/composer_app.o"
        APP_OBJ="$OUT/composer_app.o"
        cc_pi32 $ENG_CFLAGS -I"$BSP/chip" -I"$BSP/boards/fm1" $RENDER_INC $COMPOSER_INC \
            -c "$HERE/ui/gfx.c" -o "$OUT/gfx.o"
        ENGINE_OBJS="$OUT/gfx.o"
        for src in steps edit controls nav composer grid glyphs screens canvas solo; do
            o="$OUT/cmp_$src.o"
            cc_pi32 $ENG_CFLAGS $RENDER_INC $COMPOSER_INC -c "$ROOT/host/composer/$src.c" -o "$o"
            ENGINE_OBJS="$ENGINE_OBJS $o"
        done
    else
        cc_pi32 $ENG_CFLAGS -I"$BSP/chip" -I"$BSP/boards/fm1" $RENDER_INC -c "$HERE/engine_selftest.c" -o "$OUT/engine_selftest.o"
        APP_OBJ="$OUT/engine_selftest.o"
    fi
    for src in host/song/bax_rt.c host/song/bax_libc.c host/song/song_model.c host/song/song_parse.c \
               host/song/song_write.c host/render/gameboy/gb_expand.c host/render/gameboy/gb_embed.c \
               host/render/gameboy/gb_note_desc.c host/render/gameboy/gb_peak.c \
               host/render/gameboy/gb_fingerprint.c; do
        o="$OUT/eng_$(basename "$src" .c).o"
        cc_pi32 $ENG_CFLAGS $RENDER_INC -c "$ROOT/$src" -o "$o"
        ENGINE_OBJS="$ENGINE_OBJS $o"
    done
fi
cc_pi32 $CFLAGS "-DGB_RAMFN=$GB_RAMFN_DEF" $RENDER_INC -c "$ROOT/host/render/gameboy/gb_period.c" -o "$OUT/gb_period.o"
cc_pi32 $CFLAGS "-DGB_RAMFN=$GB_RAMFN_DEF" $RENDER_INC -c "$ROOT/host/render/gameboy/gb_voice.c" -o "$OUT/gb_voice.o"
cc_pi32 $CFLAGS "-DGB_RAMFN=$GB_RAMFN_DEF" $RENDER_INC -c "$ROOT/host/render/gameboy/gb_macro.c" -o "$OUT/gb_macro.o"
cc_pi32 $CFLAGS "-DGB_RAMFN=$GB_RAMFN_DEF" $RENDER_INC -c "$ROOT/host/render/gameboy/gb_note_render.c" -o "$OUT/gb_note_render.o"
cc_pi32 $CFLAGS "-DGB_RAMFN=$GB_RAMFN_DEF" -DGB_FAR_CALLS $RENDER_INC -c "$ROOT/host/render/gameboy/gb_stream.c" -o "$OUT/gb_stream.o"
cc_pi32 $CFLAGS -I"$BSP/chip" -c "$HERE/div64.c" -o "$OUT/div64.o"

"$TC/pi32v2/bin/ld" -T "$HERE/app.ld" "$OUT/crt0.o" "$OUT/vec.o" "$OUT/isr.o" \
    "$APP_OBJ" "$OUT/gb_period.o" "$OUT/gb_voice.o" "$OUT/gb_macro.o" \
    "$OUT/gb_note_render.o" "$OUT/gb_stream.o" "$OUT/div64.o" $ENGINE_OBJS -o "$OUT/$NAME.elf"
"$TC/common/bin/objcopy" -O binary -j .text "$OUT/$NAME.elf" "$OUT/text.bin"
"$TC/common/bin/objcopy" -O binary -j .data "$OUT/$NAME.elf" "$OUT/data.bin"
"$TC/common/bin/objcopy" -O binary -j .ram_text "$OUT/$NAME.elf" "$OUT/rt.bin"

python3 - "$TC" "$OUT" "$OUT/$NAME.bin" "$NAME" <<'PY'
import re, subprocess, sys
tc, out, dest, name = sys.argv[1:]
elf = f"{out}/{name}.elf"
syms = subprocess.run(
    [f"{tc}/common/bin/objdump", "-t", elf],
    capture_output=True, text=True, check=True,
).stdout
load = int(re.search(r"^([0-9a-f]+) .*\s_data_load$", syms, re.M).group(1), 16)
rt_load = int(re.search(r"^([0-9a-f]+) .*\s_rt_load$", syms, re.M).group(1), 16)
start = int(re.search(r"^([0-9a-f]+) .*\s_start$", syms, re.M).group(1), 16)
assert start == 0x02000120, hex(start)
img = bytearray(open(f"{out}/text.bin", "rb").read())
data = open(f"{out}/data.bin", "rb").read()
rt = open(f"{out}/rt.bin", "rb").read()
for at, part in sorted([(rt_load, rt), (load, data)]):
    if part:
        assert at - 0x02000120 >= len(img), "sections overlap"
        img += b"\xff" * (at - 0x02000120 - len(img)) + part
img += b"\xff" * (-len(img) % 4)
open(dest, "wb").write(img)
print(f"{name}.bin: {len(img)} bytes")
PY

echo "Built $OUT/$NAME.bin"
echo "Package (needs loader + AC79_SDK): see firmware/README.md"
