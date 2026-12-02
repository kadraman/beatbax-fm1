# BeatBax FM-1 — build and test helpers.
#
# Host targets (song model, fixtures, oracle tests):
#   make test        run full host test suite + beatbax verify oracle
#   make test-unit   compile and run C song-model unit & idempotence tests
#
# Firmware targets (JieLi pi32 toolchain under WSL/Linux):
#   From PowerShell: wsl -d Ubuntu make package
#
# Env (defaults match Felucca / local bring-up):
#   JIELI_TOOLCHAIN  toolchain root (pi32v2 clang + ld + objcopy)
#   AC79_SDK         AC79 SDK (needed by fm1pkg for uboot.boot)
#   PYTHON           host python command (default: python3)
#   CC               host C compiler (default: gcc)

PYTHON   ?= python3
CC       ?= gcc
CFLAGS   ?= -std=c99 -Wall -Wextra -Ihost/song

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
COMPOSER_SRC := $(addprefix $(COMPOSER_DIR)/,steps.c edit.c controls.c nav.c composer.c grid.c glyphs.c screens.c)
COMPOSER_TESTS := host/tests/composer
ENGINE_TESTS := host/tests/engine
SHIM_DIR  := .shim-tmp
SHIM_OBJS := $(addprefix $(SHIM_DIR)/,$(notdir $(ENGINE_SRC:.c=.o)))
# Largest pool the golden fixtures need on the host (bytes); the device pool is far smaller.
GOLDEN_POOL := 4194304

APP_DIR  := firmware/app
BUILD    := $(APP_DIR)/build
NAME     := beatbax-fm1-004
PRODUCT  := FM-1_1001
BIN      := $(BUILD)/$(NAME).bin
FWSC     := $(BUILD)/$(NAME).fwsc

export JIELI_TOOLCHAIN ?= $(HOME)/.jieli/toolchain
export AC79_SDK        ?= $(HOME)/.jieli/ac79-sdk

.DEFAULT_GOAL := help

.PHONY: help all clean build package test test-host test-unit test-coverage test-render test-compare test-engine test-composer engine-mem check-engine build-selftest render-bax embed-bax embed check-usb

help:
	@echo "BeatBax FM-1 (firmware & host tooling)"
	@echo ""
	@echo "Host targets (standard host GCC & Python):"
	@echo "  make test        run full host test suite + beatbax verify oracle"
	@echo "  make test-unit   compile and run C song-model unit & idempotence tests"
	@echo "  make test-render compile and run C Game Boy renderer unit tests"
	@echo "  make test-engine feature 009: allocator/libc/OOM/peak tests + golden fingerprints (libc, pool, shim)"
	@echo "  make test-composer feature 005: composer core (nav, controls, step math, edit ops, round-trips) + oracle"
	@echo "  make controls-matrix regenerate docs/ui/controls-matrix.md and docs/ui/screens.md (feature 005)"
	@echo "  make engine-mem  measure parse/compile memory per fixture (host upper bound)"
	@echo "  make test-compare render fixtures and compare to BeatBax CLI"
	@echo "  make check-usb   verify a connected FM-1 enumerates as USB MIDI (checklist-004 row 16)"
	@echo ""
	@echo "Firmware targets (WSL/Linux with JieLi toolchain):"
	@echo "  make check-engine compile-check the shared song engine with pi32 clang (feature 009)"
	@echo "  make build-selftest build the feature 009 engine self-test image"
	@echo "  make build-composer build the feature 005 graphical composer image"
	@echo "  make build       compile $(NAME).bin"
	@echo "  make package     build + pack $(NAME).fwsc (Felucca ota, $(PRODUCT))"
	@echo "  make clean       remove build and test outputs (keeps known-good/)"
	@echo "  make all         alias for package"
	@echo ""
	@echo "JIELI_TOOLCHAIN=$(JIELI_TOOLCHAIN)"
	@echo "AC79_SDK=$(AC79_SDK)"
	@echo "Outputs: $(BIN)  $(FWSC)"

all: package

# --- Host song-model targets ---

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

# --- Feature 009: shared device song engine ---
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

# Feature 009: compile the engine with the pinned pi32 clang (WSL/Linux).
check-engine:
	cd $(APP_DIR) && sh ./check_engine.sh

# Feature 009: build the on-device engine self-test image (WSL/Linux, JieLi toolchain).
# Regenerate its embedded data first with: python3 tools/gen-selftest-data.py
build-selftest:
	cd $(APP_DIR) && sh ./build.sh selftest

.PHONY: build-composer controls-matrix
build-composer:
	cd $(APP_DIR) && sh ./build.sh composer

# --- Feature 005: graphical composer core ---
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

test: test-host test-coverage test-render test-engine test-composer test-compare

# Host CLI: render a .bax to a mono WAV via the fixed-point renderer
#   (builds tools/render-bax; run it directly: tools/render-bax <song> <out.wav> 44100).
render-bax:
	$(CC) $(CFLAGS) -Ihost/render/gameboy \
		$(SONG_HOST) $(GB_NOTE) \
		tools/render-bax.c -o tools/render-bax

# Feature 003 Phase 2: render + compare fixtures against the BeatBax CLI oracle.
test-compare: render-bax
	$(PYTHON) tools/run-compare.py

# Feature 004: compile a .bax into the firmware song blob header.
embed-bax:
	$(CC) $(CFLAGS) -Ihost/render/gameboy \
		$(SONG_HOST) $(GB_BLOB) \
		tools/embed-bax.c -o tools/embed-bax

embed: embed-bax
	./tools/embed-bax songs/gameboy/grassland_dash.bax 44118 firmware/app/gb_song_embed.h

# Feature 004: verify a connected FM-1 enumerates as USB MIDI (checklist-004 row 16).
check-usb:
	$(PYTHON) tools/check-usb-midi.py

# --- Firmware targets (WSL/Linux) ---

build:
	cd $(APP_DIR) && sh ./build.sh

package: build
	cd $(APP_DIR) && python3 ./pack_with_felucca_ota.py \
		build/$(NAME).bin build/$(NAME).fwsc --product $(PRODUCT)

# --- Cleanup ---

clean:
	@mkdir -p $(BUILD)
	@# Drop objects and packages in build/; never touch known-good/.
	@if [ -d "$(BUILD)" ]; then find $(BUILD) -maxdepth 1 -type f ! -path '$(BUILD)/known-good/*' -delete; fi
	rm -f host/tests/test_roundtrip host/tests/test_roundtrip.exe
	rm -f host/tests/render/test_render_silence host/tests/render/test_render_silence.exe
	rm -f host/tests/render/test_voice host/tests/render/test_voice.exe
	rm -f $(foreach t,test_rt test_libc test_oom test_peak engine_dump,$(ENGINE_TESTS)/$(t) $(ENGINE_TESTS)/$(t).exe)
	rm -f tools/engine-mem tools/engine-mem.exe
	rm -f $(COMPOSER_TESTS)/test_composer $(COMPOSER_TESTS)/test_composer.exe
	rm -rf $(SHIM_DIR)
	rm -f songs/gameboy/*.canon*.bax
	@echo "cleaned build and test outputs (known-good preserved)"
