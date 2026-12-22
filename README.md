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

- **One C99 header**, no dependency: [`src/lib/zxhash.h`](src/lib/zxhash.h).
- **One-shot or streaming**, with the same results: [docs/API.md](docs/API.md).
- **Same result everywhere**: AVX-512, AVX2, SSE2, NEON, WebAssembly SIMD128 and scalar code.
- **Frozen**: results never change. See the [specification](docs/SPECIFICATION.md).

## Use Cases

- **Compression, storage, backups, databases**: detect damaged data.
- **Copies and transfers**: compare what arrived with the original.
- **Caches and build tools**: tell whether a file changed.
- **Deduplication** of your own data: find candidates with `zxh128`, then compare the bytes.

Use `zxh64` by default, `zxh32` to save space, `zxh128` to compare billions of items.

zxhash detects accidents, not attacks: collisions are easy to build on purpose. For untrusted data
or authentication, use SHA-256 or BLAKE3 (with a key to authenticate); for passwords, Argon2; for
hash tables with short keys, rapidhash or XXH3 (SipHash if the keys are untrusted).

## Benchmarks

512 KiB chunks of data in cache, one core, median GB/s:

| Machine | rapidhash | lanehash | XXH3-64 | XXH64 | **zxh64** | XXH3-128 | **zxh128** |
|---|---:|---:|---:|---:|---:|---:|---:|
| Apple M3 (NEON) | 57.5 | 29.7 | 45.0 | 16.7 | **105.8** | 44.8 | **106.5** |
| Neoverse V2 (NEON) | 31.6 | 23.8 | 31.3 | 15.3 | **51.5** | 20.7 | **49.5** |
| EPYC 9B45, Zen 5 (AVX-512) | 40.6 | 111.7 | 95.3 | 23.1 | **123.7** | 95.3 | **124.2** |
| Xeon 8581C, Emerald Rapids (AVX-512) | 32.7 | 68.5 | 54.4 | 15.3 | **68.8** | 54.6 | **66.3** |
| EPYC 7B13, Zen 3 (AVX2) | 24.3 | **73.1** | 55.6 | 10.1 | 71.1 | 55.1 | **71.3** |

The Xeon row is the best of three runs. lanehash has no NEON code, and varies from 112 to 129 GB/s on
Zen 5. On Neoverse V2, XXH3-64 runs NEON code and XXH3-128 its slower SVE code.

zxhash is often slower than XXH3 or rapidhash up to 1 KiB, than lanehash in L1 on x86, and than
rapidhash without SIMD. Details: [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

## Install

Copy the header, or use CMake or pkg-config: [docs/INSTALL.md](docs/INSTALL.md).

## Quality

- **[SMHasher3](https://gitlab.com/fwojcik/smhasher3)** (45f870d): 188 / 188 for `zxh64`, `zxh32`,
  `zxh128`, its high half alone, and `zxh64` and `zxh128` with short keys padded to reach the main
  loop. Speed tests excluded, `--extra` not run. Reproduce with `tests/smhasher3/run.sh`.
- **`make test`** compares every backend with a reference implementation and checks corruption,
  collisions and avalanche; **`make fuzz`** compares SIMD, scalar and streaming results.
- **Run on** Apple M3, Neoverse V2, Zen 3, Zen 5 and Emerald Rapids, and by the CI on Linux, macOS,
  Windows, 32-bit and big-endian targets, and WebAssembly.

## License & Credits

Copyright (c) Bertrand Lebonnois, [BSD 3-Clause](LICENSE).

Built on ideas from [lanehash](https://github.com/ccipherx/lanehash) (parallel 32x32->64 lanes,
overlapping last read) and [rapidhash](https://github.com/Nicoshev/rapidhash) (64x64->128
multiply-fold).
