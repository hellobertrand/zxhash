// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois and contributors.
 */

/* zxhash as rurban's SMHasher sees it. run.sh copies this file and zxhash.h next to Hashes.h.
 * Results are written in native order: little-endian machines only. */
#include "zxhash.h"

inline void zxhash64_test(const void* key, int len, uint32_t seed, void* out) {
    const uint64_t h = zxh64(key, (size_t)len, seed);
    memcpy(out, &h, sizeof h);
}

inline void zxhash32_test(const void* key, int len, uint32_t seed, void* out) {
    const uint32_t h = zxh32(key, (size_t)len, seed);
    memcpy(out, &h, sizeof h);
}

inline void zxhash128_test(const void* key, int len, uint32_t seed, void* out) {
    const zxh128_t h = zxh128(key, (size_t)len, seed);
    memcpy(out, &h.lo, 8);
    memcpy((char*)out + 8, &h.hi, 8);
}
