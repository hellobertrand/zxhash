// SPDX-License-Identifier: BSD-3-Clause
/*
 * ZXH - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois and contributors.
 */

/* Uses the header as an application would. Built by CTest under strict warnings, and by
 * tests/packaging/CMakeLists.txt against an installed zxh. */
#include <zxh.h>

#include <cstdio>

int main() {
    const char msg[] = "zxh";
    const zxh128_t h = zxh128(msg, sizeof msg - 1, 0);
    const uint32_t w = zxh32(msg, sizeof msg - 1, 0);
    std::printf("zxh %d.%d.%d, backend %s\n", ZXH_VERSION_MAJOR, ZXH_VERSION_MINOR,
                ZXH_VERSION_PATCH, zxh_backend());
    return h.lo == zxh64(msg, sizeof msg - 1, 0) && w == (uint32_t)(h.lo ^ (h.lo >> 32)) ? 0 : 1;
}
