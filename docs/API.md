# API

Everything is in `zxhash.h`: C99 or C++11, no allocation, no global state, nothing to link.

```c
#include <zxhash.h>

uint32_t h32 = zxh32(data, size, seed);
uint64_t h64  = zxh64(data, size, seed);
zxh128_t h128 = zxh128(data, size, seed);   /* h128.lo, h128.hi */
```

| Function | Result |
|---|---|
| `uint64_t zxh64(const void* p, size_t len, uint64_t seed)` | 64-bit hash |
| `uint32_t zxh32(const void* p, size_t len, uint64_t seed)` | `h ^ (h >> 32)` of `zxh64`, truncated to 32 bits |
| `zxh128_t zxh128(const void* p, size_t len, uint64_t seed)` | `lo` is `zxh64`, `hi` a second reduction of the same state and, up to 640 bytes, of the sum of the words |
| `const char* zxh_backend(void)` | `"avx512"`, `"avx2"`, `"sse2"`, `"sve2"`, `"neon"`, `"rvv"`, `"lasx"`, `"lsx"`, `"wasm-simd128"` or `"scalar"` |

- `p` needs no alignment, and may be `NULL` when `len` is 0. Nothing is read outside `len` bytes.
- Any `seed` is valid; use 0 if you need none.
- Up to 8 bytes, two inputs of the same length never have the same `zxh64` for a given seed: 64-bit
  integers never collide. `zxh32` does not have this property.
- The functions are `static inline` and thread-safe.
- The results may change before version 1.0: see [Stability](SPECIFICATION.md#stability).
- To store a result, write it in a fixed byte order: the returned integers are the same on
  every machine, their bytes in memory are not.

## Streaming

For data that arrives in pieces: a file read in chunks, a network stream.

```c
zxh_state_t st;                    /* about 1.2 KB, on the stack if you like */
zxh_init(&st, seed);
while ((n = fread(buf, 1, sizeof buf, f)) > 0) zxh_update(&st, buf, n);
uint64_t h = zxh_digest64(&st);    /* equal to zxh64() of the whole file */
```

| Function | Effect |
|---|---|
| `void zxh_init(zxh_state_t* st, uint64_t seed)` | Starts, or starts over |
| `void zxh_update(zxh_state_t* st, const void* ptr, size_t len)` | Adds the next bytes |
| `uint64_t zxh_digest64(const zxh_state_t* st)` | `zxh64` of the bytes received so far |
| `uint32_t zxh_digest32(const zxh_state_t* st)` | `zxh32` of the same |
| `zxh128_t zxh_digest128(const zxh_state_t* st)` | `zxh128` of the same |

- The result does not depend on how the data was cut, nor on the backend.
- A digest does not change the state: more data can follow.
- Nothing to allocate or free. A plain copy of the state continues independently.
- One state must not be used by two threads at once.
- The total may exceed 4 GiB, on 32-bit machines too.
- Prefer pieces of 4 KiB or more, and the one-shot functions when all the data is in memory.
- Do not store a state or send it to another machine: only the results are portable.

## Compile-time options

Define them before including the header, the same way in every file of a program. None changes
a result.

| Macro | Effect |
|---|---|
| `ZXH_SCALAR` | No SIMD. For code that may not touch vector registers, such as a kernel; much slower on long inputs |
| `ZXH_NO_INT128` | Do not use `unsigned __int128` |
| `ZXH_MEMCPY(dst, src, n)` | Your own `memcpy`. Default: `__builtin_memcpy` with GCC and Clang, else `memcpy` |
| `ZXH_PREFETCH` | Software prefetch distance in bytes, 0 for none. Default, in strides of 384 bytes: 8 with AVX-512, 16 with SVE2, 2 with AVX2, 1 with LASX and LSX, 0 elsewhere. With AVX-512, LASX and LSX, streaming prefetches too |

The backend follows the compiler flags: `-mavx2`, `-mavx512f`, `-march=native`, `/arch:AVX2`.
Without any, x86-64 gets SSE2 and AArch64 gets NEON. SVE2, about 20 % faster on Neoverse V2, needs
`-march=armv9-a`. LoongArch gets LSX if the compiler enables it, as GCC 14 does by default; else
`-mlsx`. LASX, up to twice faster in the cache, needs `-mlasx`. To choose at run time, see below.

RISC-V gets the scalar backend, which runs on any 64-bit CPU. The RVV backend needs the vector
extension, version 1.0: `-march=rv64gcv`. It then uses 128 bits of the registers. When every target
CPU has wider ones, say so: `-march=rv64gcv_zvl256b`, or `zvl512b`. A CPU with narrower registers
than promised gives wrong results.

If every target CPU reads unaligned words fast, as the SpacemiT X60 does, `-mtune=generic-ooo` with
GCC 14 speeds up inputs of up to 640 bytes.

`ZXH_VERSION_MAJOR`, `ZXH_VERSION_MINOR`, `ZXH_VERSION_PATCH` and `ZXH_VERSION_NUMBER`
(for example 100 for 0.1.0) give the version.

## Run-time dispatch

`zxhash_dispatch.h`, optional, holds the same functions with the backend picked for the CPU the
program runs on. It has a file to compile: see
[INSTALL.md](INSTALL.md#one-binary-for-several-cpus).

| Function | Same as |
|---|---|
| `zxh32_dispatch`, `zxh64_dispatch`, `zxh128_dispatch` | `zxh32`, `zxh64`, `zxh128` |
| `zxh_update_dispatch` | `zxh_update`; the other streaming functions are those of `zxhash.h` |
| `zxh_backend_dispatch` | `zxh_backend` |

Results are the same. On x86-64 it chooses between AVX-512, AVX2 and SSE2, on 64-bit ARM with Linux
or Android between SVE2 and NEON, and on 64-bit LoongArch with Linux between LASX, LSX and scalar
code; elsewhere there is one backend, and nothing to choose.

## What it is not for

Collisions are easy to build on purpose, for every output size, `zxh128` included: with a known
seed, any first 384 bytes can be replaced as long as the next 384 are adjusted. Do not use zxhash to
identify data an attacker may choose, to authenticate anything, or in a hash table exposed to
untrusted keys.
