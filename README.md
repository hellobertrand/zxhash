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
- **Same result everywhere**: AVX-512, AVX2, SSE2, NEON, RVV, LASX, LSX, WebAssembly SIMD128 and scalar code.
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

512 KiB chunks of data in the CPU's L2 cache, one core, median GB/s, the fastest hash in bold.

64-bit hashes:

<p align="center">
  <a href="docs/images/bench-l2.svg">
    <img src="docs/images/bench-l2.svg" alt="Throughput on 512 KiB chunks in L2: zxh64 is fastest on Apple M3, Neoverse V2, AMD Zen 5, Loongson 3C5000L and SpacemiT X60, and level with lanehash on AMD Zen 3" width="100%">
  </a>
</p>

| Machine | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| Apple M3 (NEON) | **108.9** | 58.2 | 30.0 | 45.0 | 16.8 |
| Neoverse V2 (NEON) | **49.5** | 30.7 | 23.5 | 28.1 | 15.6 |
| EPYC 9B45, Zen 5 (AVX-512) | **122.2** | 40.4 | 109.7 | 92.8 | 23.0 |
| EPYC 7B13, Zen 3 (AVX2) | **66.6** | 24.2 | 66.2 | 54.3 | 10.1 |
| Loongson 3C5000L (LASX) | **25.1** | 13.0 | 12.8 | 16.2 | 8.7 |
| SpacemiT X60 (RVV) | **2.3** | 1.4 | 0.5 | 1.4 | 1.7 |

128-bit hashes:

<p align="center">
  <a href="docs/images/bench-l2-128.svg">
    <img src="docs/images/bench-l2-128.svg" alt="Throughput on 512 KiB chunks in L2: zxh128 is fastest on Apple M3, Neoverse V2, AMD Zen 5, Loongson 3C5000L and SpacemiT X60, and level with lanehash128 on AMD Zen 3" width="100%">
  </a>
</p>

| Machine | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| Apple M3 (NEON) | **108.9** | 29.9 | 45.0 |
| Neoverse V2 (NEON) | **47.5** | 23.6 | 28.1 |
| EPYC 9B45, Zen 5 (AVX-512) | **122.7** | 109.3 | 92.1 |
| EPYC 7B13, Zen 3 (AVX2) | **65.9** | 65.7 | 54.6 |
| Loongson 3C5000L (LASX) | **25.1** | 12.7 | 16.3 |
| SpacemiT X60 (RVV) | **2.3** | 0.5 | 1.4 |

Details: [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

## Install

Copy the header, or use CMake or pkg-config: [docs/INSTALL.md](docs/INSTALL.md).

## Command line

`zxhsum` works like `sha256sum`. It is built and installed with the CMake project:

```bash
zxhsum *.iso > sums.txt     # zxh64; -H 32 or -H 128 for the others, -s for a seed
zxhsum -c sums.txt          # check them
```

Each line holds the function, the version of the results, the seed, the checksum and the file:

```text
ZXH64   v0.1  s0  db58c89da514b48d  file
```

Files summed with other results than `v0.1` are reported as not checked, not as corrupted.
Every option is in the [man page](src/cli/zxhsum.1.md).

## Quality

- **[SMHasher3](https://gitlab.com/fwojcik/smhasher3)**: 252 / 252 for `zxh64`, `zxh32`,
  `zxh128`, its high half alone, and `zxh64` and `zxh128` with short keys padded to reach each
  of the two loops. All tests but speed, with `--extra`. Reproduce with `tests/smhasher3/run.sh`.

  | SMHasher3 name | Hash | Verification value |
  |:---|:---|:---|
  | `zxhash-64` | `zxh64` | `0xBE01DCB7` |
  | `zxhash-32` | `zxh32` | `0x5F493F1B` |
  | `zxhash-128` | `zxh128` | `0xC3A35EB5` |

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
