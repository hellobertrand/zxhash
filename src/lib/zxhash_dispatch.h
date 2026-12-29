/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * zxhash - Fast non-cryptographic hash
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/**
 * @file zxhash_dispatch.h
 * @brief The functions of zxhash.h, with the backend picked at run time.
 *
 * Optional: zxhash.h alone picks its backend at compile time. For one binary that uses AVX2 or
 * AVX-512 on the x86-64 CPUs that have them, SVE2 on the ARM ones, with Linux or Android, or LASX
 * on the LoongArch ones, with Linux. Elsewhere, these are the functions of zxhash.h.
 * Same results as zxhash.h, on every CPU. Needs zxhash_dispatch.c, see docs/INSTALL.md.
 */
#ifndef ZXHASH_DISPATCH_H
#define ZXHASH_DISPATCH_H

#include "zxhash.h"

#if defined(__cplusplus)
extern "C" {
#endif

/** @brief zxh32() with the best backend of this CPU. */
uint32_t zxh32_dispatch(const void* p, size_t len, uint64_t seed);

/** @brief zxh64() with the best backend of this CPU. */
uint64_t zxh64_dispatch(const void* p, size_t len, uint64_t seed);

/** @brief zxh128() with the best backend of this CPU. */
zxh128_t zxh128_dispatch(const void* p, size_t len, uint64_t seed);

/**
 * @brief zxh_update() with the best backend of this CPU.
 *
 * The state is that of zxhash.h: use zxh_init() before, zxh_digest64(), zxh_digest32() or
 * zxh_digest128() after.
 */
void zxh_update_dispatch(zxh_state_t* st, const void* ptr, size_t len);

/** @brief Name of the backend picked for this CPU, as zxh_backend(). */
const char* zxh_backend_dispatch(void);

#if defined(__cplusplus)
}
#endif

#endif /* ZXHASH_DISPATCH_H */
