#!/bin/bash -eu
# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.

# build <fuzzer name> [ISA flags...]: one fuzzer per SIMD backend, each against the scalar one.
build() {
    local name=$1
    shift
    $CC $CFLAGS -Isrc/lib -c tests/fuzz/scalar.c -o "$name-scalar.o"
    $CC $CFLAGS "$@" -Isrc/lib -c tests/fuzz/fuzz_zxhash.c -o "$name.o"
    $CXX $CXXFLAGS "$name.o" "$name-scalar.o" -o "$OUT/$name" $LIB_FUZZING_ENGINE
}

build zxhash_fuzzer
# Every hosted runner has AVX2; not all have AVX-512, which the tests cover under Intel SDE.
if [ "$(uname -m)" = x86_64 ]; then
    build zxhash_fuzzer_avx2 -mavx2
fi
