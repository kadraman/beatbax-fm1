# BeatBax FM-1 — build and test helpers.
#
# Host targets (standard host GCC & Python): `make test` runs the full suite.
# Firmware targets (JieLi pi32 toolchain under WSL/Linux): `make package`.
# Emulator targets (fm1-emu master; see docs/emulator.md).
#
# Env (defaults match Felucca / local bring-up):
#   JIELI_TOOLCHAIN  toolchain root (pi32v2 clang + ld + objcopy)
#   AC79_SDK         AC79 SDK (needed by fm1pkg for uboot.boot)
#   PYTHON           host python command (default: python3)
#   CC               host C compiler (default: gcc)
#   FM1_EMU_DIR      fm1-emu directory (fm1-emu / fm1-live binaries)

PYTHON   ?= python3
CC       ?= gcc
CFLAGS   ?= -std=c99 -Wall -Wextra -Ihost/song
EMU_DRIVER := $(PYTHON) tools/emulator/run_emu.py
# The user guides are Markdown; `make docs-pdf` prints them through a headless
# Edge/Chrome (tools/md-to-pdf.py, no Python packages needed). Point MD2PDF_BROWSER
# at the browser if it is not in a standard location.
MD2PDF   := $(PYTHON) tools/md-to-pdf.py
DOCS_PDF := docs/beatbax-fm-guide.pdf docs/beatbax-fm1-tutorial.pdf
DOC_SHOTS := $(wildcard docs/ui/screenshots/*.png docs/ui/screenshots/*/*.png)

# Shared engine sources (feature 009). SONG_CORE is the allocation-aware, stdio-free
# song model/parser/writer; SONG_HOST adds the host-only file helpers (song_io).
SONG_CORE := host/song/bax_rt.c host/song/bax_libc.c host/song/song_model.c \
	host/song/song_parse.c host/song/song_write.c
SONG_HOST := $(SONG_CORE) host/song/song_io.c
GB_DIR    := host/render/gameboy
GB_VOICE  := $(GB_DIR)/gb_period.c $(GB_DIR)/gb_voice.c
GB_NOTE   := $(GB_VOICE) $(GB_DIR)/gb_macro.c $(GB_DIR)/gb_render.c $(GB_DIR)/gb_note_render.c \
	$(GB_DIR)/gb_note_desc.c $(GB_DIR)/gb_expand.c $(GB_DIR)/gb_song_render.c
GB_BLOB   := $(GB_NOTE) $(GB_DIR)/gb_embed.c $(GB_DIR)/gb_peak.c $(GB_DIR)/gb_stream.c \
	$(GB_DIR)/gb_fingerprint.c
ENGINE_SRC := $(SONG_CORE) $(GB_BLOB)
# Feature 005: portable composer core (navigation, control map, step math, model edits, controller).
COMPOSER_DIR := host/composer
COMPOSER_SRC := $(addprefix $(COMPOSER_DIR)/,steps.c edit.c controls.c nav.c composer.c grid.c glyphs.c screens.c canvas.c solo.c)
COMPOSER_TESTS := host/tests/composer
ENGINE_TESTS := host/tests/engine
SHIM_DIR  := .shim-tmp
SHIM_OBJS := $(addprefix $(SHIM_DIR)/,$(notdir $(ENGINE_SRC:.c=.o)))
# Largest pool the golden fixtures need on the host (bytes); the device pool is far smaller.
GOLDEN_POOL := 4194304

APP_DIR  := firmware/app
BUILD    := $(APP_DIR)/build
PRODUCT  := FM-1_1001
# Default image: the current app. NAME_PLAYER (the device player) embeds grassland_dash
# and is used for the emulator audio correlation. Names are product-stable: they no
# longer carry the feature number that first shipped the image.
NAME        := beatbax-fm1-composer
NAME_PLAYER := beatbax-fm1-player
NAME_SELFTEST := beatbax-fm1-selftest
FWSC        := $(BUILD)/$(NAME).fwsc
FWSC_PLAYER := $(BUILD)/$(NAME_PLAYER).fwsc
FWSC_SELFTEST := $(BUILD)/$(NAME_SELFTEST).fwsc

export JIELI_TOOLCHAIN ?= $(HOME)/.jieli/toolchain
export AC79_SDK        ?= $(HOME)/.jieli/ac79-sdk

.DEFAULT_GOAL := help

.PHONY: help all clean build build-player build-selftest build-loader package package-player \
	package-selftest test test-host test-unit \
	test-coverage test-render test-compare test-engine test-composer engine-mem render-bax \
	controls-matrix canvas-doc docs-pdf emu-run emu-test emu-correlate

help:
	@echo "BeatBax FM-1 (firmware & host tooling)"
	@echo ""
	@echo "Test (host GCC & Python):"
	@echo "  make test            full host test suite + beatbax verify oracle"
	@echo "  make test-engine     song engine: allocator/libc/OOM/peak + golden fingerprints"
	@echo "  make test-composer   composer core: nav/controls/step math/edit ops + oracle"
	@echo "  make test-render     Game Boy renderer unit tests"
	@echo "  make test-compare    render fixtures and compare to BeatBax CLI"
	@echo "  make engine-mem      measure parse/compile memory per fixture (feature 010)"
	@echo "  make controls-matrix regenerate docs/ui/controls-matrix.md + screens.md"
	@echo "  make docs-pdf        print docs/*.pdf from the Markdown user guides"
	@echo ""
	@echo "Build (JieLi pi32 toolchain, WSL/Linux):"
	@echo "  make build           build the composer image ($(NAME).bin)"
	@echo "  make package         build + pack the composer ($(FWSC))"
	@echo "  make build-player    build the device player ($(NAME_PLAYER).bin)"
	@echo "  make package-player  build + pack the device player ($(FWSC_PLAYER))"
	@echo "  make build-selftest  build the engine self-test ($(NAME_SELFTEST).bin)"
	@echo "  make package-selftest build + pack the self-test ($(FWSC_SELFTEST))"
	@echo "  make all             alias for package"
	@echo ""
	@echo "Emulator (fm1-emu master; set FM1_EMU_DIR):"
	@echo "  make emu-run         open the firmware in a window (fm1-live)"
	@echo "  make emu-test        headless boot + capture WAV/LCD"
	@echo "  make emu-correlate   correlate device-player audio vs the host renderer"
	@echo ""
	@echo "  make clean           remove build and test outputs (keeps known-good/)"
	@echo ""
	@echo "JIELI_TOOLCHAIN=$(JIELI_TOOLCHAIN)"
	@echo "AC79_SDK=$(AC79_SDK)"

all: package

# --- Host song-model tests ---

test-unit:
	$(CC) $(CFLAGS) $(SONG_HOST) \
		host/tests/test_roundtrip.c -o host/tests/test_roundtrip
	./host/tests/test_roundtrip

test-host:
	$(PYTHON) tools/verify-bax.py

test-coverage:
	$(PYTHON) tools/test-bax-coverage.py

test-render:
	$(CC) $(CFLAGS) -Ihost/render/gameboy \
		host/render/gameboy/gb_period.c host/render/gameboy/gb_voice.c \
		host/tests/render/test_voice.c -o host/tests/render/test_voice
	./host/tests/render/test_voice
	$(CC) $(CFLAGS) -Ihost/render/gameboy \
		host/render/gameboy/gb_period.c host/render/gameboy/gb_voice.c \
		host/render/gameboy/gb_render.c \
		host/tests/render/test_render_note.c -o host/tests/render/test_render_note
	./host/tests/render/test_render_note
	$(CC) $(CFLAGS) -Ihost/render/gameboy \
		$(SONG_HOST) $(GB_NOTE) \
		host/tests/render/test_song_render.c -o host/tests/render/test_song_render
	./host/tests/render/test_song_render
	$(CC) $(CFLAGS) -Ihost/render/gameboy \
		$(SONG_HOST) $(GB_VOICE) host/render/gameboy/gb_render.c \
		host/tests/render/test_render_silence.c -o host/tests/render/test_render_silence
	./host/tests/render/test_render_silence
	$(CC) $(CFLAGS) -Ihost/render/gameboy \
		$(SONG_HOST) $(GB_BLOB) \
		host/tests/render/test_stream.c -o host/tests/render/test_stream
	./host/tests/render/test_stream

# --- Song engine ---
# Allocator, libc shim, OOM refusal, streaming peak, source scan, and the golden
# fingerprints in three modes (host libc, deterministic pool, freestanding shim).
test-engine: engine-tests-build
	./$(ENGINE_TESTS)/test_rt
	./$(ENGINE_TESTS)/test_libc
	./$(ENGINE_TESTS)/test_oom
	./$(ENGINE_TESTS)/test_peak
	$(PYTHON) $(ENGINE_TESTS)/scan.py
	$(PYTHON) $(ENGINE_TESTS)/run.py ./$(ENGINE_TESTS)/engine_dump
	$(PYTHON) $(ENGINE_TESTS)/run.py ./$(ENGINE_TESTS)/engine_dump --pool $(GOLDEN_POOL)
	$(PYTHON) $(ENGINE_TESTS)/run.py ./$(SHIM_DIR)/engine_dump_shim --pool $(GOLDEN_POOL)
	$(PYTHON) tools/gen-selftest-data.py --check

.PHONY: engine-tests-build shim-build
engine-tests-build: shim-build
	$(CC) $(CFLAGS) -Ihost/render/gameboy $(SONG_CORE) $(ENGINE_TESTS)/test_rt.c -o $(ENGINE_TESTS)/test_rt
	$(CC) $(CFLAGS) -Ihost/render/gameboy $(SONG_CORE) $(ENGINE_TESTS)/test_libc.c -o $(ENGINE_TESTS)/test_libc
	$(CC) $(CFLAGS) -Ihost/render/gameboy $(ENGINE_SRC) $(ENGINE_TESTS)/test_oom.c -o $(ENGINE_TESTS)/test_oom
	$(CC) $(CFLAGS) -Ihost/render/gameboy $(ENGINE_SRC) $(ENGINE_TESTS)/test_peak.c -o $(ENGINE_TESTS)/test_peak
	$(CC) $(CFLAGS) -Ihost/render/gameboy $(ENGINE_SRC) host/song/song_io.c \
		$(ENGINE_TESTS)/engine_dump.c -o $(ENGINE_TESTS)/engine_dump

# The engine compiled the way the firmware compiles it: -DBAX_FREESTANDING with the
# compat/ headers on the path, so any stray libc call fails to compile or link.
shim-build:
	mkdir -p $(SHIM_DIR)
	for f in $(ENGINE_SRC); do \
		$(CC) $(CFLAGS) -Ihost/render/gameboy -DBAX_FREESTANDING -Ifirmware/app/compat \
			-c $$f -o $(SHIM_DIR)/$$(basename $$f .c).o || exit 1; \
	done
	$(CC) $(CFLAGS) -Ihost/render/gameboy -c host/song/song_io.c -o $(SHIM_DIR)/song_io.o
	$(CC) $(CFLAGS) -Ihost/render/gameboy -c $(ENGINE_TESTS)/engine_dump.c -o $(SHIM_DIR)/engine_dump.o
	$(CC) $(SHIM_OBJS) $(SHIM_DIR)/song_io.o $(SHIM_DIR)/engine_dump.o -o $(SHIM_DIR)/engine_dump_shim

# Per-fixture memory use (parse / write / compile / minimum pool / stack depth) on the
# host. Pointers are 8 bytes here and 4 on the device, so these are upper bounds.
engine-mem:
	$(CC) $(CFLAGS) -Ihost/render/gameboy $(ENGINE_SRC) host/song/song_io.c \
		tools/engine-mem.c -o tools/engine-mem
	./tools/engine-mem $(filter-out %.canon.bax %.canon2.bax,$(wildcard songs/*/*.bax songs/*/*/*.bax))

# --- Composer core ---
# Portable C (no LCD / Felucca): the whole composer controller is driven by input events
# and tested on the host, including edits applied to every fixture and BeatBax oracle
# verification of the songs the edit operations produce. The freestanding compile loop
# proves the core uses no libc beyond the bax_* shim (it is built into the firmware).
test-composer:
	mkdir -p $(SHIM_DIR)
	for f in $(COMPOSER_SRC); do \
		$(CC) $(CFLAGS) -I$(COMPOSER_DIR) -DBAX_FREESTANDING -Ifirmware/app/compat \
			-c $$f -o $(SHIM_DIR)/composer_$$(basename $$f .c).o || exit 1; \
	done
	$(CC) $(CFLAGS) -I$(COMPOSER_DIR) -Ihost/render/gameboy $(SONG_HOST) $(GB_BLOB) $(COMPOSER_SRC) \
		$(COMPOSER_TESTS)/test_composer.c -o $(COMPOSER_TESTS)/test_composer
	$(PYTHON) tools/test-composer.py

# Regenerate the composer docs that are derived from the code (controls.c, the screen renderers).
controls-matrix:
	mkdir -p docs/ui
	$(CC) $(CFLAGS) -I$(COMPOSER_DIR) -Ihost/render/gameboy $(SONG_HOST) $(GB_BLOB) $(COMPOSER_SRC) $(COMPOSER_TESTS)/test_composer.c -o $(COMPOSER_TESTS)/test_composer
	$(COMPOSER_TESTS)/test_composer --matrix > docs/ui/controls-matrix.md
	$(COMPOSER_TESTS)/test_composer --screens > docs/ui/screens.md

# Render every composer page through the pixel canvas to PPMs in docs/ui/screenshots (feature 005 D9).
canvas-doc:
	mkdir -p docs/ui/screenshots
	$(CC) $(CFLAGS) -I$(COMPOSER_DIR) -Ihost/render/gameboy $(SONG_HOST) $(GB_BLOB) $(COMPOSER_SRC) $(COMPOSER_TESTS)/test_canvas.c -o $(COMPOSER_TESTS)/test_canvas
	$(COMPOSER_TESTS)/test_canvas docs/ui/screenshots

# --- Documentation PDFs ---
# The committed user guides: docs/beatbax-fm-guide.md (reference) and
# docs/beatbax-fm1-tutorial.md (lessons). Both are printed from the Markdown so the
# PDFs cannot drift from the text; screenshots are inlined by tools/md-to-pdf.py.
docs-pdf: $(DOCS_PDF)

docs/beatbax-fm-guide.pdf: docs/beatbax-fm-guide.md tools/md-to-pdf.py $(DOC_SHOTS)
	$(MD2PDF) $< $@

docs/beatbax-fm1-tutorial.pdf: docs/beatbax-fm1-tutorial.md tools/md-to-pdf.py $(DOC_SHOTS)
	$(MD2PDF) $< $@ --break-h2

test: check-eol test-host test-coverage test-render test-engine test-composer test-compare

# Host CLI: render a .bax to a mono WAV via the fixed-point renderer
#   (builds tools/render-bax; run it directly: tools/render-bax <song> <out.wav> 44100).
render-bax:
	$(CC) $(CFLAGS) -Ihost/render/gameboy \
		$(SONG_HOST) $(GB_NOTE) \
		tools/render-bax.c -o tools/render-bax

# Render + compare fixtures against the BeatBax CLI oracle.
test-compare: render-bax
	$(PYTHON) tools/run-compare.py

# --- Firmware targets (WSL/Linux) ---

# Shell scripts must be LF: a CRLF checkout makes `sh build.sh` die with
# "set: Illegal option -" (see .gitattributes: `*.sh text eol=lf`). git's own
# end-of-line view is the check, so it works the same in WSL and on Windows.
check-eol:
	@bad=$$(git ls-files --eol '*.sh' | grep -E 'w/(crlf|mixed)' || true); \
	if [ -n "$$bad" ]; then \
		echo "error: shell script(s) with CRLF endings (sh fails: 'set: Illegal option -')"; \
		echo "$$bad"; \
		echo "fix: git add --renormalize . ; then re-check out the file"; \
		exit 1; \
	fi

build: check-eol
	cd $(APP_DIR) && sh ./build.sh composer

build-player:
	cd $(APP_DIR) && sh ./build.sh player

build-selftest:
	cd $(APP_DIR) && sh ./build.sh selftest

# The update loader (ota.bin), built from the felucca-bsp source. Packaging uses this
# instead of the gitignored known-good/felucca-ota.bin (extracted from a Felucca release),
# so the build is reproducible from committed sources alone.
build-loader:
	cd $(APP_DIR) && sh ./build_loader.sh

package: build build-loader
	cd $(APP_DIR) && python3 ./pack_with_felucca_ota.py \
		build/$(NAME).bin build/$(NAME).fwsc --product $(PRODUCT) --ota build/ota.bin

package-player: build-player build-loader
	cd $(APP_DIR) && python3 ./pack_with_felucca_ota.py \
		build/$(NAME_PLAYER).bin build/$(NAME_PLAYER).fwsc --product $(PRODUCT) --ota build/ota.bin

package-selftest: build-selftest build-loader
	cd $(APP_DIR) && python3 ./pack_with_felucca_ota.py \
		build/$(NAME_SELFTEST).bin build/$(NAME_SELFTEST).fwsc --product $(PRODUCT) --ota build/ota.bin

# --- Emulator (fm1-emu) pre-hardware testing ---
# FM1_EMU_DIR points at the directory with fm1-emu / fm1-live (see docs/emulator.md).
emu-run:
	$(EMU_DRIVER) run --fwsc $(FWSC)

emu-test:
	$(EMU_DRIVER) test --fwsc $(FWSC) --wav $(BUILD)/emu.wav

emu-correlate: render-bax
	$(EMU_DRIVER) correlate --fwsc $(FWSC_PLAYER) --song songs/gameboy/grassland_dash.bax

# --- Cleanup ---

clean:
	# Build outputs (top-level only; the committed known-good/ images live under firmware/app/ and are untouched).
	rm -f $(BUILD)/*.o $(BUILD)/*.bin $(BUILD)/*.elf $(BUILD)/*.fwsc $(BUILD)/*.map $(BUILD)/*.dis
	rm -f host/tests/test_roundtrip host/tests/test_roundtrip.exe
	rm -f host/tests/render/test_render_silence host/tests/render/test_render_silence.exe
	rm -f host/tests/render/test_voice host/tests/render/test_voice.exe
	rm -f host/tests/render/test_render_note host/tests/render/test_render_note.exe
	rm -f host/tests/render/test_song_render host/tests/render/test_song_render.exe
	rm -f host/tests/render/test_stream host/tests/render/test_stream.exe
	rm -f $(foreach t,test_rt test_libc test_oom test_peak engine_dump,$(ENGINE_TESTS)/$(t) $(ENGINE_TESTS)/$(t).exe)
	rm -f tools/engine-mem tools/engine-mem.exe
	rm -f tools/render-bax tools/render-bax.exe
	rm -f $(COMPOSER_TESTS)/test_composer $(COMPOSER_TESTS)/test_composer.exe
	rm -rf $(SHIM_DIR)
	rm -f songs/gameboy/*.canon*.bax
	@echo "cleaned build and test outputs (known-good preserved)"
