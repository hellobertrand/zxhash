# zxhash - Very Fast Non-Cryptographic Hash for Checksums

[![Build](https://github.com/hellobertrand/zxhash/actions/workflows/build.yml/badge.svg)](https://github.com/hellobertrand/zxhash/actions/workflows/build.yml)
[![Fuzzing](https://github.com/hellobertrand/zxhash/actions/workflows/fuzzing.yml/badge.svg)](https://github.com/hellobertrand/zxhash/actions/workflows/fuzzing.yml)
[![SMHasher3](https://img.shields.io/badge/SMHasher3-252%2F252-brightgreen)](#quality)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/hellobertrand/zxhash/badge)](https://scorecard.dev/viewer/?uri=github.com/hellobertrand/zxhash)
[![License](https://img.shields.io/badge/license-BSD--3--Clause-blue)](LICENSE)

zxhash is a very fast non-cryptographic hash algorithm for bulk data. It detects accidental corruption,
works on any size, and is at its best from 4 KiB, the size of a memory page.

```c
#include "zxhash.h"

uint64_t zxh64(const void* p, size_t len, uint64_t seed);
uint32_t zxh32(const void* p, size_t len, uint64_t seed);
zxh128_t zxh128(const void* p, size_t len, uint64_t seed);   /* .lo is zxh64 */
```

- **One C99 header**, no dependency: [`src/lib/zxhash.h`](src/lib/zxhash.h).
- **One-shot or streaming**, with the same results: [docs/API.md](docs/API.md).
- **Same result everywhere**: AVX-512, AVX2, SSE2, SVE2, NEON, RVV, LASX, LSX, WebAssembly SIMD128 and scalar code.
- **Specified**: [docs/SPECIFICATION.md](docs/SPECIFICATION.md). Results may change before 1.0: do
  not store them long term yet.

## Use Cases

- **Compression, storage, backups, databases**: detect damaged data.
- **Copies and transfers**: compare what arrived with the original.
- **Caches and build tools**: tell whether a file changed.
- **Deduplication** of your own data: find candidates with `zxh128`, then compare the bytes.

Use `zxh64` by default, `zxh32` to save space, `zxh128` to compare billions of items.

zxhash detects accidents, not attacks: collisions are easy to build on purpose. For untrusted data
or authentication, use SHA-256 or BLAKE3; for passwords, Argon2; for hash tables with short keys, rapidhash or XXH3.

## Benchmarks

Data already in the CPU cache, one core, median GB/s. The tables are for 512 KiB chunks, the fastest
hash in bold.

64-bit hashes:

<p align="center">
  <a href="docs/images/bench-curves.svg">
    <img src="docs/images/bench-curves.svg" alt="Speed of zxh64, XXH3-64, rapidhash and lanehash from 1 byte to 2 MiB on Apple M3, Neoverse V2, AMD Zen 5 and AMD Zen 3" width="100%">
  </a>
</p>

| Machine | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| Apple M3 (NEON) | **78.6** | 57.6 | 29.7 | 44.9 | 16.7 |
| Neoverse V2 (SVE2) | **53.4** | 31.9 | 24.4 | 28.3 | 16.0 |
| EPYC 9B45, Zen 5 (AVX-512) | **126.7** | 40.4 | 111.2 | 97.0 | 23.0 |
| EPYC 7B13, Zen 3 (AVX2) | **76.6** | 24.2 | 69.7 | 55.3 | 10.1 |
| Loongson 3C5000L (LASX) | **25.5** | 13.0 | 12.8 | 15.7 | 8.7 |
| SpacemiT X60 (RVV) | **2.2** | 1.4 | 0.5 | 1.4 | 1.7 |

128-bit hashes:

<p align="center">
  <a href="docs/images/bench-curves-128.svg">
    <img src="docs/images/bench-curves-128.svg" alt="Speed of zxh128, XXH3-128 and lanehash128 from 1 byte to 2 MiB on Apple M3, Neoverse V2, AMD Zen 5 and AMD Zen 3" width="100%">
  </a>
</p>

| Machine | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| Apple M3 (NEON) | **78.6** | 29.7 | 44.9 |
| Neoverse V2 (SVE2) | **50.8** | 24.4 | 28.4 |
| EPYC 9B45, Zen 5 (AVX-512) | **126.7** | 111.8 | 97.2 |
| EPYC 7B13, Zen 3 (AVX2) | **72.8** | 68.4 | 54.2 |
| Loongson 3C5000L (LASX) | **25.5** | 12.8 | 16.3 |
| SpacemiT X60 (RVV) | **2.2** | 0.5 | 1.4 |

Details: [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

## Install

Copy the header, or use CMake or pkg-config: [docs/INSTALL.md](docs/INSTALL.md).

## Quality

- **[SMHasher3](https://gitlab.com/fwojcik/smhasher3)**: 252 / 252 for `zxh64`, `zxh32`,
  `zxh128`, its high half alone, and `zxh64` and `zxh128` with short keys padded to reach each
  of the two loops. All tests but speed, with `--extra`. Reproduce with `tests/smhasher3/run.sh`.
  Logs, and those of rurban/smhasher: [docs/quality](docs/quality/README.md).

  | SMHasher3 name | Hash | Verification value |
  |:---|:---|:---|
  | `zxhash-64` | `zxh64` | `0x49B8C42E` |
  | `zxhash-32` | `zxh32` | `0xEB1F33D9` |
  | `zxhash-128` | `zxh128` | `0xE2D7C995` |

- **Known limit of `zxh64` and `zxh32`**: up to 640 bytes, if 8 bytes of input take one exact value, set
  by the key or the internal state, a change of the 8 bytes next to them can be missed. By accident,
  that is about 1 chance in 2^64. `zxh128` does not have it.
- **`make test`** compares every backend with a reference implementation and checks corruption,
  collisions and avalanche.
- **Fuzzing**: SIMD, scalar and streaming results are compared on random inputs, with address and
  undefined-behavior sanitizers, every week and on pull requests that change the code. Run it with
  `make fuzz`.
- **Same results everywhere**: CI runs the tests on Linux, macOS, Windows, WebAssembly, and
  32-bit and big-endian targets.

## License & Credits

Copyright (c) Bertrand Lebonnois, [BSD 3-Clause](LICENSE).

Inspired by [lanehash](https://github.com/ccipherx/lanehash) (parallel 32x32->64 lanes,
overlapping last read) and [rapidhash](https://github.com/Nicoshev/rapidhash) (64x64->128
multiply-fold).

The constants are outputs of [splitmix64](https://prng.di.unimi.it/splitmix64.c) by Sebastiano
Vigna (public domain), after [Steele, Lea and Flood, 2014](https://doi.org/10.1145/2714064.2660195).
