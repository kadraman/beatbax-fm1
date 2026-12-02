#!/usr/bin/env python3
# Copyright 2026 BeatBax FM-1 Contributors
# SPDX-License-Identifier: Apache-2.0
"""Feature 009 source scan (SC-002).

The shared song engine runs on the FM-1, which has no C library, no FPU use on
the first audio path, and no stdio. This test fails if an engine core file uses
a forbidden construct. Comments and string literals are stripped first, so prose
that mentions "float" is fine.

Run from the repository root.
"""
import os
import re
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))

# Engine core: compiled for both host and firmware.
CORE = [
    "host/song/bax_rt.c", "host/song/bax_rt.h",
    "host/song/bax_libc.c", "host/song/bax_libc.h",
    "host/song/song_model.c", "host/song/song_model.h",
    "host/song/song_parse.c", "host/song/song_parse.h",
    "host/song/song_write.c", "host/song/song_write.h",
    "host/render/gameboy/gb_expand.c", "host/render/gameboy/gb_expand.h",
    "host/render/gameboy/gb_embed.c", "host/render/gameboy/gb_embed.h",
    "host/render/gameboy/gb_note_desc.c", "host/render/gameboy/gb_note_desc.h",
    "host/render/gameboy/gb_peak.c", "host/render/gameboy/gb_peak.h",
    "host/render/gameboy/gb_fingerprint.c", "host/render/gameboy/gb_fingerprint.h",
    "host/render/gameboy/gb_macro.c", "host/render/gameboy/gb_macro.h",
    "host/render/gameboy/gb_period.c", "host/render/gameboy/gb_period.h",
    "host/render/gameboy/gb_voice.c", "host/render/gameboy/gb_voice.h",
    "host/render/gameboy/gb_render.c", "host/render/gameboy/gb_render.h",
    "host/render/gameboy/gb_note_render.c", "host/render/gameboy/gb_note_render.h",
    "host/render/gameboy/gb_stream.c", "host/render/gameboy/gb_stream.h",
    # Feature 005: the composer core is portable and also links into the firmware.
    "host/composer/steps.c", "host/composer/steps.h",
    "host/composer/edit.c", "host/composer/edit.h",
    "host/composer/nav.c", "host/composer/nav.h",
    "host/composer/controls.c", "host/composer/controls.h",
    "host/composer/composer.c", "host/composer/composer.h",
    "host/composer/grid.c", "host/composer/grid.h",
    "host/composer/glyphs.c", "host/composer/glyphs.h",
    "host/composer/screens.c", "host/composer/screens.h",
]

# Composer files may not use libc calls the freestanding bax_libc does not provide
# (it provides memset/memcpy/memcmp through the BSP plus the bax_* helpers).
COMPOSER_FORBIDDEN = [
    r"\bmemmove\b", r"\bstrcpy\b", r"\bstrcat\b", r"\bstrncat\b", r"\bstrrchr\b",
    r"\bstrtok\b", r"\bsscanf\b", r"\bsnprintf\b",
]

# Files allowed to include the system header (path -> headers).
ALLOWED_INCLUDES = {
    # The hosted branch of bax_libc.h and the libc backend of bax_rt.c.
    "host/song/bax_libc.h": {"string.h", "stdlib.h", "ctype.h"},
    "host/song/bax_rt.c": {"string.h", "stdlib.h"},
}
# Renderer files that use only memset/memcpy/memcmp (the BSP provides them).
MEM_ONLY = {
    "host/render/gameboy/gb_macro.c", "host/render/gameboy/gb_period.c",
    "host/render/gameboy/gb_voice.c", "host/render/gameboy/gb_render.c",
    "host/render/gameboy/gb_note_render.c", "host/render/gameboy/gb_stream.c",
}

FORBIDDEN_INCLUDES = ["stdio.h", "stdlib.h", "ctype.h", "math.h", "string.h", "time.h", "errno.h"]
FORBIDDEN_TOKENS = [
    r"\bfloat\b", r"\bdouble\b", r"\batof\b", r"\bstrtod\b", r"\bstrtof\b",
    r"\bqsort\b", r"\bsprintf\b", r"\bfopen\b", r"\bprintf\b", r"\bputs\b",
]
RAW_ALLOC = [r"\bmalloc\s*\(", r"\bcalloc\s*\(", r"\brealloc\s*\(", r"(?<![A-Za-z0-9_])free\s*\(", r"\bstrdup\s*\("]
# Math library calls (word followed by '(').
MATH = [r"\b(sin|cos|tan|exp|log|pow|sqrt|floor|ceil|round|fabs|fmod)\s*\("]


def strip(src: str) -> str:
    """Remove comments and string/char literals (keep #include <...> lines)."""
    out = []
    i, n = 0, len(src)
    while i < n:
        c = src[i]
        nxt = src[i + 1] if i + 1 < n else ""
        if c == "/" and nxt == "*":
            j = src.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("\n" * src.count("\n", i, j))
            i = j
        elif c == "/" and nxt == "/":
            j = src.find("\n", i)
            i = n if j < 0 else j
        elif c == '"':
            # keep #include "x.h" text intact by only blanking non-include strings
            line_start = src.rfind("\n", 0, i) + 1
            if src[line_start:i].lstrip().startswith("#include"):
                j = src.find('"', i + 1)
                out.append(src[i:j + 1])
                i = j + 1
                continue
            j = i + 1
            while j < n and src[j] != '"':
                j += 2 if src[j] == "\\" else 1
            out.append('""')
            i = j + 1
        elif c == "'":
            j = i + 1
            while j < n and src[j] != "'":
                j += 2 if src[j] == "\\" else 1
            out.append("''")
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def selftest() -> int:
    """The scanner must flag real violations and ignore comments/strings."""
    bad = 'float x = 1.0f;\nvoid f(void) { free(p); sqrt(2); atof("1"); }\n#include <stdio.h>\n'
    ok = '/* float double atof */ // free(p)\nconst char *s = "float malloc(";\nint bax_free_x(void);\n'
    hits = lambda t: sum(len(re.findall(p, strip(t))) for p in FORBIDDEN_TOKENS + RAW_ALLOC + MATH)
    inc = re.findall(r"#\s*include\s*<([^>]+)>", strip(bad))
    if hits(bad) < 4 or inc != ["stdio.h"] or hits(ok) != 0:
        print(f"FAIL: scanner self-test (bad hits={hits(bad)}, includes={inc}, ok hits={hits(ok)})")
        return 1
    return 0


def main() -> int:
    if selftest() != 0:
        return 1
    problems = []
    scanned = 0
    for rel in CORE:
        path = os.path.join(ROOT, rel)
        if not os.path.exists(path):
            # gb_peak.* arrives with T030; absence is not an error before then.
            if "gb_peak" in rel:
                continue
            problems.append(f"{rel}: file missing")
            continue
        scanned += 1
        with open(path, "r", encoding="utf-8") as fh:
            text = strip(fh.read())
        allowed = set(ALLOWED_INCLUDES.get(rel, ()))
        if rel in MEM_ONLY:
            allowed.add("string.h")

        for m in re.finditer(r"#\s*include\s*<([^>]+)>", text):
            hdr = m.group(1)
            if hdr in FORBIDDEN_INCLUDES and hdr not in allowed:
                line = text.count("\n", 0, m.start()) + 1
                problems.append(f"{rel}:{line}: forbidden include <{hdr}>")

        exempt_alloc = rel == "host/song/bax_rt.c"
        checks = [(p, "forbidden construct") for p in FORBIDDEN_TOKENS]
        checks += [(p, "math library call") for p in MATH]
        if not exempt_alloc:
            checks += [(p, "raw allocator (use bax_malloc family)") for p in RAW_ALLOC]
        if rel.startswith("host/composer/"):
            checks += [(p, "libc call missing from freestanding bax_libc") for p in COMPOSER_FORBIDDEN]
        for pat, why in checks:
            for m in re.finditer(pat, text):
                line = text.count("\n", 0, m.start()) + 1
                problems.append(f"{rel}:{line}: {why}: {m.group(0).strip()}")

    if problems:
        print("FAIL: engine core source scan")
        for p in problems:
            print("  " + p)
        return 1
    print(f"PASS: engine core source scan ({scanned} files, no float/stdio/libc/raw allocator)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
