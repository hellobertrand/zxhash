# zxhash - Very Very Fast Checksum

[![Build](https://github.com/hellobertrand/zxhash/actions/workflows/build.yml/badge.svg)](https://github.com/hellobertrand/zxhash/actions/workflows/build.yml)
[![License](https://img.shields.io/badge/license-BSD--3--Clause-blue)](LICENSE)

zxhash is a non-cryptographic checksum that detects accidental corruption, tuned for data chunks
of 4 KiB and more.

```c
#include "zxhash.h"

uint64_t zxh64(const void* p, size_t len, uint64_t seed);
uint32_t zxh32(const void* p, size_t len, uint64_t seed);
zxh128_t zxh128(const void* p, size_t len, uint64_t seed);   /* .lo is zxh64 */
```

- **One C99 header**, no dependency: copy [`src/lib/zxhash.h`](src/lib/zxhash.h).
- **Streaming**: `zxh_init`, `zxh_update`, `zxh_digest64`, with the same results
  ([docs/API.md](docs/API.md#streaming)).
- **Same result everywhere**: AVX-512, AVX2, SSE2, NEON, WebAssembly SIMD128 and scalar
  backends, chosen at compile time.
- **Frozen**: `zxh64` and `zxh32` never change; the high half of `zxh128` is still provisional.
- **Specified**: [docs/SPECIFICATION.md](docs/SPECIFICATION.md), with reference values.

## Benchmarks

512 KiB chunks of data in cache, one core, median GB/s:

| Machine | rapidhash | lanehash | XXH3-64 | XXH64 | **zxh64** | XXH3-128 | **zxh128** |
|---|---:|---:|---:|---:|---:|---:|---:|
| Apple M3 (NEON) | 57.5 | 29.7 | 45.0 | 16.7 | **105.8** | 44.8 | **106.5** |
| Neoverse V2 (NEON) | 31.6 | 23.8 | 31.3 | 15.3 | **51.5** | 20.7 | **49.5** |
| EPYC 9B45, Zen 5 (AVX-512) | 40.6 | 111.7 | 95.3 | 23.1 | **123.7** | 95.3 | **124.2** |
| EPYC 7B13, Zen 3 (AVX2) | 24.3 | **73.1** | 55.6 | 10.1 | 71.1 | 55.1 | **71.3** |

lanehash is its published C version, v0.5.1, which has no NEON code. On Zen 5 it varies between
runs, from 112 to 129 GB/s. On Neoverse V2, XXH3-64 is its NEON code; XXH3-128 is the slower SVE
code that `-march=native` selects.

It is not the fastest everywhere: XXH3 or rapidhash is often ahead up to 1 KiB, lanehash on Zen 3
and, when the data fits in L1, on Zen 5, and rapidhash in builds without SIMD. All sizes, short
keys and conditions: [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

## Install

Copy the header, or use CMake (`find_package(zxhash)`, `zxhash::zxhash`) or `pkg-config libzxhash`:
[docs/INSTALL.md](docs/INSTALL.md). The functions and compile-time options are described in
[docs/API.md](docs/API.md).

## Quality

- `make test` compares every backend with a separate reference implementation, then checks bit
  flips, bit pairs, bursts, swaps, truncation, planted constants, constant data, 32-bit
  collision counts and avalanche, and runs under ASan and UBSan.
- SMHasher3 (45f870d), `--test=All` without the speed tests: 188 of 188 for `zxh64`, for
  `zxh32`, and for a variant that pads short keys so that every test goes through the main
  loop. `zxh128` passes the same tests, whole, reduced to its high half, and padded. `--extra`
  has not been run.
- Run so far on Apple M3, Neoverse V2, Zen 5 (AVX-512 included) and Zen 3; the additions for
  `zxh128` on Apple M3 only.
- Neither compiled nor run so far: MSVC, 32-bit ARM, big-endian. The CI covers them.

## Limits

zxhash detects accidents, not attacks. Collisions are easy to build on purpose, `zxh128`
included. Do not use it for authentication, to identify untrusted data, or in hash tables
exposed to untrusted keys.

## License & Credits

Copyright (c) Bertrand Lebonnois and contributors, [BSD 3-Clause](LICENSE).

Built on ideas from [lanehash](https://github.com/ccipherx/lanehash) (parallel 32x32->64 lanes,
overlapping last read) and [rapidhash](https://github.com/Nicoshev/rapidhash) (64x64->128
multiply-fold).
