// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois and contributors.
 */

/* Uses the header as an application would. Built by CTest under strict warnings, and by
 * tests/packaging/CMakeLists.txt against an installed zxhash. */
#include <zxhash.h>

#include <cstdio>

int main() {
    const char msg[] = "zxhash";
    const zxh128_t h = zxh128(msg, sizeof msg - 1, 0);
    zxh_state_t st;
    const uint32_t w = zxh32(msg, sizeof msg - 1, 0);
    std::printf("zxhash %d.%d.%d, backend %s\n", ZXH_VERSION_MAJOR, ZXH_VERSION_MINOR,
                ZXH_VERSION_PATCH, zxh_backend());
    zxh_init(&st, 0);
    zxh_update(&st, msg, sizeof msg - 1);
    return zxh_digest64(&st) == h.lo && h.lo == zxh64(msg, sizeof msg - 1, 0) &&
                   w == (uint32_t)(h.lo ^ (h.lo >> 32))
               ? 0
               : 1;
}
