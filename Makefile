# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois.

# Top-level convenience Makefile (wraps CMake)
#
# Usage:
#   make              Configure and build the tests (Release)
#   make test         Build and run every test (parallel)
#   make test-rosetta SSE2 and AVX2 backends on Apple silicon (results, not speed)
#   make test-wasm    WebAssembly SIMD128 backend (Emscripten and Node.js)
#   make fuzz         Run the fuzzer for FUZZ_SECONDS (clang with libFuzzer, not Apple's)
#   make bench        Speed against memcpy, rapidhash, lanehash and xxHash
#   make format       Format source code with clang-format
#   make format-check Check formatting (CI mode)
#   make lint         Scan sources for non-ASCII characters and integer suffixes (CI mirror)
#   make man          Regenerate src/cli/zxhsum.1 from src/cli/zxhsum.1.md (pandoc)
#   make man-check    Check that src/cli/zxhsum.1 is up to date (CI mode)
#   make doc          Generate Doxygen documentation
#   make clean        Remove build directories
#
# Override build directory:  make BUILD=mybuild
# Pass extra CMake flags:   make CMAKE_EXTRA="-DZXH_NATIVE_ARCH=OFF"

BUILD       ?= build
CMAKE       ?= cmake
CMAKE_EXTRA ?=
JOBS        ?= $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)

.PHONY: all test test-rosetta test-wasm fuzz bench charts format format-check lint man man-check doc clean

# ── Build ────────────────────────────────────────────────────
all:
	@$(CMAKE) -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Release $(CMAKE_EXTRA)
	@$(CMAKE) --build $(BUILD) -j$(JOBS)

# ── Test ─────────────────────────────────────────────────────
test:
	@$(CMAKE) -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Release -DZXH_BUILD_TESTS=ON $(CMAKE_EXTRA)
	@$(CMAKE) --build $(BUILD) -j$(JOBS)
	@cd $(BUILD) && ctest --output-on-failure -j$(JOBS)

# Rosetta runs AVX2 but only advertises it when asked to.
test-rosetta:
	@$(CMAKE) -S . -B $(BUILD)-rosetta -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=x86_64 \
	    $(CMAKE_EXTRA)
	@$(CMAKE) --build $(BUILD)-rosetta -j$(JOBS)
	@cd $(BUILD)-rosetta && ROSETTA_ADVERTISE_AVX=1 ctest --output-on-failure -L quick -j$(JOBS)

# "cd &&" before cmake: the PATH of emsdk has a directory of that name, which make would run.
test-wasm:
	@emcmake $(CMAKE) -S . -B $(BUILD)-wasm -DCMAKE_BUILD_TYPE=Release $(CMAKE_EXTRA)
	@cd $(BUILD)-wasm && $(CMAKE) --build . -j$(JOBS)
	@cd $(BUILD)-wasm && ctest --output-on-failure -L quick -j$(JOBS)

# ── Fuzzing ──────────────────────────────────────────────────
# As .clusterfuzzlite/build.sh, for this machine. The corpus is kept in $(BUILD)-fuzz/corpus.
FUZZ_CC      ?= $(firstword $(wildcard /opt/homebrew/opt/llvm/bin/clang /usr/local/opt/llvm/bin/clang) clang)
FUZZ_FLAGS   ?= -march=native
FUZZ_SECONDS ?= 60
fuzz:
	@mkdir -p $(BUILD)-fuzz/corpus
	@$(FUZZ_CC) -g -O1 $(FUZZ_FLAGS) -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all \
	    -Isrc/lib tests/fuzz/fuzz_zxhash.c tests/fuzz/scalar.c -o $(BUILD)-fuzz/zxhash_fuzzer
	@cd $(BUILD)-fuzz && ./zxhash_fuzzer -max_total_time=$(FUZZ_SECONDS) corpus

# ── Benchmark ────────────────────────────────────────────────
# Run it alone on an idle machine. Downloads the other hashes, see cmake/zxhashBench.cmake.
bench:
	@$(CMAKE) -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Release -DZXH_BUILD_BENCH=ON $(CMAKE_EXTRA)
	@$(CMAKE) --build $(BUILD) -j$(JOBS) --target zxhash_bench
	@$(abspath $(BUILD))/zxhash_bench

# Redraws docs/images from the tables of docs/BENCHMARKS.md.
charts:
	@python3 tests/bench/charts.py

# ── Formatting ───────────────────────────────────────────────
format:
	@$(CMAKE) -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Release $(CMAKE_EXTRA)
	@$(CMAKE) --build $(BUILD) --target format

format-check:
	@$(CMAKE) -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Release $(CMAKE_EXTRA)
	@$(CMAKE) --build $(BUILD) --target format-check

# ── Lint (mirrors .github/workflows/quality.yml) ─────────────
# U or ULL only: unsigned long (UL/LU) is 32 bits on Windows; LLU is ULL
# reordered. A number after % or . is a printf conversion (%02u, %6llu).
SUFFIX_RE := (^|[^%.0-9A-Za-z_])(0[xX][0-9a-fA-F]+|0[bB][01]+|[0-9]+)(u|[uU][lL]|[lL]{1,2}[uU]|u[lL]{2}|U(l[lL]|Ll))([^0-9A-Za-z_]|$$)
lint:
	@echo "Scanning for non-ASCII characters in .c and .h files..."
	@files=$$(find . -type f \( -name '*.c' -o -name '*.h' \) \
	    -not -path './$(BUILD)/*' -not -path './.git/*' -not -path './build*/*' 2>/dev/null); \
	if [ -z "$$files" ]; then echo "No source files found."; exit 0; fi; \
	LC_ALL=C perl -ne \
	  'if (/[^[:ascii:]]/) { print "$$ARGV:$$.:$$_"; $$bad=1 } \
	   END { exit($$bad ? 1 : 0) }' \
	  $$files \
	&& echo "OK: No non-ASCII characters found." \
	|| { echo "ERROR: Non-ASCII characters found in source files."; exit 1; }
	@echo "Scanning for unsigned suffixes other than U and ULL..."
	@rc=0; git --no-pager grep -nE --untracked '$(SUFFIX_RE)' -- '*.c' '*.cc' '*.h' || rc=$$?; \
	if [ $$rc -eq 0 ]; then echo "ERROR: unsigned suffix other than U or ULL found."; exit 1; fi; \
	if [ $$rc -ne 1 ]; then echo "ERROR: git grep failed (exit $$rc)."; exit 1; fi; \
	echo "OK: All unsigned suffixes are U or ULL."

# ── Man page ─────────────────────────────────────────────────
# src/cli/zxhsum.1 is committed, so building never needs pandoc.
# CI pins the pandoc version: another one may render differently.
# -smart keeps "--option" as two hyphens instead of an en dash.
PANDOC    ?= pandoc
MAN_FLAGS := --standalone --from markdown-smart --to man --shift-heading-level-by=-1 \
             -M header="User Commands" -M footer=zxhash
man:
	@$(PANDOC) $(MAN_FLAGS) src/cli/zxhsum.1.md -o src/cli/zxhsum.1

man-check:
	@$(PANDOC) $(MAN_FLAGS) src/cli/zxhsum.1.md | diff -u src/cli/zxhsum.1 - \
	    || { echo "src/cli/zxhsum.1 is stale: run 'make man'"; exit 1; }

# ── Documentation ────────────────────────────────────────────
doc:
	@$(CMAKE) -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Release $(CMAKE_EXTRA)
	@$(CMAKE) --build $(BUILD) --target doc

# ── Clean ────────────────────────────────────────────────────
clean:
	@rm -rf $(BUILD) $(BUILD)-rosetta $(BUILD)-wasm
