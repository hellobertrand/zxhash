# make test   : every backend this machine can run, against the reference in tests/unit/test.c
# make bench  : zxh, rapidhash, lanehash, XXH3-64, XXH3-128, XXH64 and memcpy, native build
# RAPIDHASH_DIR must hold rapidhash.h (default: the copy vendored by ../zxc), LANEHASH_DIR lanehash.c.
# XXHASH_DIR must hold xxhash.h, unless the system has it (Debian: libxxhash-dev).
CC ?= cc
CXX ?= c++
CFLAGS ?= -O3 -std=c99 -Wall -Wextra -pedantic
RAPIDHASH_DIR ?= ../zxc/src/lib/vendors
LANEHASH_DIR ?= ../lanehash/lanehash-c
XXHASH_DIR ?= $(patsubst %/xxhash.h,%,$(firstword $(wildcard /opt/homebrew/include/xxhash.h)))
OUT ?= build
HDR = src/lib/zxh.h
TEST = tests/unit/test.c
BENCH = tests/bench/bench.c

ARCH := $(shell uname -m)
VARIANTS = native scalar noint128 sanitize
FLAGS_native =
FLAGS_scalar = -DZXH_SCALAR
FLAGS_noint128 = -DZXH_SCALAR -DZXH_NO_INT128
FLAGS_sanitize = -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all
FLAGS_sse2 = $(X86)
FLAGS_avx2 = $(X86) -mavx2
FLAGS_avx512 = $(X86) -mavx512f
ifneq (,$(filter x86_64 amd64,$(ARCH)))
VARIANTS += avx2
MARCH = -march=native
ifneq (,$(shell grep -m1 -o avx512f /proc/cpuinfo 2>/dev/null))
VARIANTS += avx512
endif
endif

all: test

$(OUT)/test_%: $(TEST) $(HDR)
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) $(FLAGS_$*) -Isrc/lib $(TEST) -o $@

# the full corruption tests run once; the other backends only have to match the reference
test: $(VARIANTS:%=$(OUT)/test_%)
	$(OUT)/test_native
	for v in $(filter-out native,$(VARIANTS)); do $(OUT)/test_$$v quick || exit 1; done

# macOS on Apple silicon: x86 backends through Rosetta (results only, not speed)
test-rosetta:
	$(MAKE) X86="-arch x86_64" $(OUT)/test_sse2 $(OUT)/test_avx2
	$(OUT)/test_sse2 quick
	$(OUT)/test_avx2 quick

test-wasm: $(TEST) $(HDR)
	@mkdir -p $(OUT)
	emcc $(CFLAGS) -msimd128 -sALLOW_MEMORY_GROWTH -Isrc/lib $(TEST) -o $(OUT)/test_wasm.js
	node $(OUT)/test_wasm.js quick

$(OUT)/bench: $(BENCH) $(HDR)
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) $(MARCH) -Isrc/lib -I$(LANEHASH_DIR) -I$(RAPIDHASH_DIR) $(XXHASH_DIR:%=-isystem %) $(BENCH) $(LANEHASH_DIR)/lanehash.c -o $@
bench: $(OUT)/bench
	$(OUT)/bench

clean:
	rm -rf $(OUT)
.PHONY: all test test-rosetta test-wasm bench clean
