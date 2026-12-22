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
- **Frozen**: the results of `zxh64`, `zxh32` and `zxh128` never change.
- **Specified**: [docs/SPECIFICATION.md](docs/SPECIFICATION.md), with reference values.

## Use Cases

zxhash suits checks that must read all the data, which its speed makes cheap enough to leave on:

- **Compression**: check that each decompressed chunk is intact.
- **Storage and backups**: detect files silently damaged by a disk.
- **Databases and file systems**: check every page read.
- **Copies and transfers**: compare what arrived with the original, streaming if needed.
- **Caches and build tools**: tell whether a file changed without trusting its date.
- **Deduplication** of your own data: find candidates with `zxh128`, then compare the bytes.

`zxh64` is the default choice. `zxh32` saves space, but misses about one corruption in 4 billion.
`zxh128` is for comparing billions of items with each other.

| For | Use instead |
|---|---|
| Passwords | Argon2 |
| Signatures, authentication, untrusted files | SHA-256 or BLAKE3, with a key to authenticate |
| Hash tables with short keys | rapidhash or XXH3; SipHash if the keys are untrusted |

## Benchmarks

512 KiB chunks of data in cache, one core, median GB/s:

| Machine | rapidhash | lanehash | XXH3-64 | XXH64 | **zxh64** | XXH3-128 | **zxh128** |
|---|---:|---:|---:|---:|---:|---:|---:|
| Apple M3 (NEON) | 57.5 | 29.7 | 45.0 | 16.7 | **105.8** | 44.8 | **106.5** |
| Neoverse V2 (NEON) | 31.6 | 23.8 | 31.3 | 15.3 | **51.5** | 20.7 | **49.5** |
| EPYC 9B45, Zen 5 (AVX-512) | 40.6 | 111.7 | 95.3 | 23.1 | **123.7** | 95.3 | **124.2** |
| Xeon 8581C, Emerald Rapids (AVX-512) | 32.7 | 68.5 | 54.4 | 14.8 | **68.8** | 54.6 | **66.3** |
| EPYC 7B13, Zen 3 (AVX2) | 24.3 | **73.1** | 55.6 | 10.1 | 71.1 | 55.1 | **71.3** |

lanehash is its published C version, v0.5.1, which has no NEON code. On Zen 5 it varies between
runs, from 112 to 129 GB/s. On Neoverse V2, XXH3-64 is its NEON code; XXH3-128 is the slower SVE
code that `-march=native` selects.

It is not the fastest everywhere: XXH3 or rapidhash is often ahead up to 1 KiB, lanehash on Zen 3
and, when the data fits in L1, on Zen 5 and Xeon, and rapidhash in builds without SIMD. On the
Xeon, zxh64 and lanehash are level in L2. All sizes, short
keys and conditions: [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

## Install

Copy the header, or use CMake (`find_package(zxhash)`, `zxhash::zxhash`) or `pkg-config libzxhash`:
[docs/INSTALL.md](docs/INSTALL.md). The functions and compile-time options are described in
[docs/API.md](docs/API.md).

## Quality

- `make test` compares every backend with a separate reference implementation, then checks bit
  flips, bit pairs, bursts, swaps, truncation, planted constants, constant data, 32-bit
  collision counts and avalanche, and runs under ASan and UBSan.
- `make fuzz` checks that SIMD, scalar and streaming results agree on random data and cuts.
- Run on Apple M3, Neoverse V2, Zen 5 (AVX-512 included) and Zen 3, and by the CI on Linux, macOS
  and Windows (MSVC), 32-bit x86 and Arm, big-endian machines under QEMU, and WebAssembly.

[SMHasher3](https://gitlab.com/fwojcik/smhasher3) (45f870d), every test of `--test=All` but speed,
on Apple M3:

| Hash | Passed |
|---|---:|
| `zxh64` | 188 / 188 |
| `zxh32` | 188 / 188 |
| `zxh128` | 188 / 188 |
| `zxh128`, high half alone | 188 / 188 |
| `zxh64`, short keys padded | 188 / 188 |
| `zxh128`, short keys padded | 188 / 188 |

Most of these tests use short keys, which skip the main loop; the padded variants send them
through it. `--extra` has not been run. To reproduce, in about half an hour:
`tests/smhasher3/run.sh`.

## Limits

zxhash detects accidents, not attacks. Collisions are easy to build on purpose, `zxh128`
included. Do not use it for authentication, to identify untrusted data, or in hash tables
exposed to untrusted keys.

## License & Credits

Copyright (c) Bertrand Lebonnois, [BSD 3-Clause](LICENSE).

Built on ideas from [lanehash](https://github.com/ccipherx/lanehash) (parallel 32x32->64 lanes,
overlapping last read) and [rapidhash](https://github.com/Nicoshev/rapidhash) (64x64->128
multiply-fold).
