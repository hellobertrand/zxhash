// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois and contributors.
 */

/* zxhash as SMHasher3 sees it. run.sh copies this file and zxhash.h into hashes/. */
#include "Platform.h"
#include "Hashlib.h"

#include "zxhash.h"

/* zxhash defines its results as integers computed from little-endian input, so the bytes written
 * are the little-endian ones whatever the machine, and there is no byte-swapped flavour. */
static void put64(uint64_t v, void* out, uint32_t at) {
    PUT_U64<false>(COND_BSWAP(v, isBE()), (uint8_t*)out, at);
}

static void zxhash_64_fn(const void* in, const size_t len, const seed_t seed, void* out) {
    put64(zxh64(in, len, (uint64_t)seed), out, 0);
}

static void zxhash_32_fn(const void* in, const size_t len, const seed_t seed, void* out) {
    PUT_U32<false>(COND_BSWAP(zxh32(in, len, (uint64_t)seed), isBE()), (uint8_t*)out, 0);
}

static void zxhash_128_fn(const void* in, const size_t len, const seed_t seed, void* out) {
    const zxh128_t h = zxh128(in, len, (uint64_t)seed);
    put64(h.lo, out, 0);
    put64(h.hi, out, 8);
}

/* The high half alone: a weakness there would hide behind the low half. */
static void zxhash_128_hi_fn(const void* in, const size_t len, const seed_t seed, void* out) {
    put64(zxh128(in, len, (uint64_t)seed).hi, out, 0);
}

/* Most tests use short keys, which never reach the loops. These variants put them, after their
 * length + 1, at the start of a zeroed buffer that does: .mid the loop for 193 to 640 bytes, .pad
 * the main one. */
template <size_t N>
static zxh128_t padded(const void* in, size_t len, uint64_t seed) {
    uint8_t b[N] = {0};
    if (len > sizeof b - 8) return zxh128(in, len, seed);
    PUT_U64<false>(COND_BSWAP((uint64_t)len + 1, isBE()), b, 0);
    if (len) memcpy(b + 8, in, len);
    return zxh128(b, sizeof b, seed);
}

template <size_t N>
static void zxhash_64_padded_fn(const void* in, const size_t len, const seed_t seed, void* out) {
    put64(padded<N>(in, len, (uint64_t)seed).lo, out, 0);
}

template <size_t N>
static void zxhash_128_padded_fn(const void* in, const size_t len, const seed_t seed, void* out) {
    const zxh128_t h = padded<N>(in, len, (uint64_t)seed);
    put64(h.lo, out, 0);
    put64(h.hi, out, 8);
}

REGISTER_FAMILY(zxhash,
   $.src_url    = "https://github.com/hellobertrand/zxhash",
   $.src_status = HashFamilyInfo::SRC_ACTIVE
 );

#define ZXHASH_ENTRY(NAME, DESC, BITS, VERIFICATION, FN)      \
    REGISTER_HASH(NAME,                                       \
       $.desc            = DESC,                              \
       $.hash_flags      = FLAG_HASH_ENDIAN_INDEPENDENT,      \
       $.impl_flags      = FLAG_IMPL_MULTIPLY_64_128 |        \
                           FLAG_IMPL_CANONICAL_BOTH |         \
                           FLAG_IMPL_LICENSE_BSD,             \
       $.bits            = BITS,                              \
       $.verification_LE = VERIFICATION,                      \
       $.verification_BE = VERIFICATION,                      \
       $.hashfn_native   = FN,                                \
       $.hashfn_bswap    = FN                                 \
     )

ZXHASH_ENTRY(zxhash_64, "zxh64", 64, 0xECA92424, zxhash_64_fn);
ZXHASH_ENTRY(zxhash_32, "zxh32", 32, 0xFC3E523D, zxhash_32_fn);
ZXHASH_ENTRY(zxhash_128, "zxh128", 128, 0xF603E389, zxhash_128_fn);
ZXHASH_ENTRY(zxhash_128__hi, "zxh128, high half", 64, 0x3FC2A443, zxhash_128_hi_fn);
ZXHASH_ENTRY(zxhash_64__pad, "zxh64, short keys padded to the main loop", 64, 0x46EFB6E5, zxhash_64_padded_fn<776>);
ZXHASH_ENTRY(zxhash_128__pad, "zxh128, short keys padded to the main loop", 128, 0x6A3D3E9B, zxhash_128_padded_fn<776>);
ZXHASH_ENTRY(zxhash_64__mid, "zxh64, short keys padded to 328 bytes", 64, 0x573DF751, zxhash_64_padded_fn<328>);
ZXHASH_ENTRY(zxhash_128__mid, "zxh128, short keys padded to 328 bytes", 128, 0x9143B5F3, zxhash_128_padded_fn<328>);
