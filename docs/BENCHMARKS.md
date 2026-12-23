# Benchmarks

Median GB/s from `make bench`, version 0.1.0: one core, `-march=native`, each hash seeding the next.
Compiled with clang 21 on Apple M3 and GCC 14.4 on the other machines.

Each row says where the data sits. L1 and L2 are the first two levels of the CPU cache: L1 is the
smallest and fastest, L2 larger and a little slower, both close to the core. "L1" rows walk through
32 KiB of data, "L2" rows through 2 MiB, "DRAM" rows through 512 MiB, too much for any cache, so
they read main memory. Where L2 holds less than 2 MiB, "L2" rows also read L3, the next level.

lanehash is v0.5.1, which has no NEON code. xxHash is 0.8.4; XXH3 is timed without a seed, its fastest form.

## Long inputs

![Throughput with data in L1, in L2 and in main memory, on five CPUs](images/bench-levels.svg)

### Apple M3 (NEON)

GB/s, higher is better:

| chunk, data | zxh64 | zxh128 | rapidhash | lanehash | XXH3-64 | XXH64 | XXH3-128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 21.6 | 21.7 | **28.4** | 11.1 | 24.7 | 12.5 | 23.1 |
| 32 KiB, L1 | **113.0** | 112.6 | 57.2 | 29.4 | 44.4 | 16.5 | 44.4 |
| 4 KiB, L2 | **79.5** | 77.3 | 51.2 | 25.4 | 41.2 | 16.0 | 40.8 |
| 64 KiB, L2 | **106.2** | 105.8 | 57.5 | 29.6 | 44.5 | 16.7 | 44.7 |
| 512 KiB, L2 | 105.8 | **106.5** | 57.5 | 29.7 | 45.0 | 16.7 | 44.8 |
| 2 MiB, L2 | 106.9 | **107.2** | 57.7 | 29.8 | 44.8 | 16.7 | 44.9 |
| 2 MiB, DRAM | 54.4 | **56.4** | 48.4 | 29.0 | 40.8 | 16.4 | 41.3 |

### Neoverse V2 (NEON)

GB/s, higher is better:

| chunk, data | zxh64 | zxh128 | rapidhash | lanehash | XXH3-64 | XXH64 | XXH3-128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 14.9 | 14.5 | **20.0** | 8.3 | 19.4 | 13.0 | 17.6 |
| 32 KiB, L1 | **55.5** | **55.5** | 34.2 | 23.1 | 29.6 | 16.0 | 29.5 |
| 4 KiB, L2 | **40.4** | 40.1 | 30.1 | 20.2 | 27.0 | 15.6 | 26.5 |
| 64 KiB, L2 | 51.5 | **51.6** | 32.4 | 24.0 | 28.5 | 16.0 | 28.5 |
| 512 KiB, L2 | **54.8** | 53.5 | 33.0 | 24.5 | 28.8 | 16.1 | 28.7 |
| 2 MiB, L2 | 53.6 | **54.1** | 33.0 | 24.8 | 28.7 | 16.1 | 28.8 |
| 2 MiB, DRAM | **24.4** | 24.3 | 22.4 | 20.4 | 21.7 | 14.0 | 21.6 |

### EPYC 9B45 (Zen 5, AVX-512)

GB/s, higher is better:

| chunk, data | zxh64 | zxh128 | rapidhash | lanehash | XXH3-64 | XXH64 | XXH3-128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 24.6 | 24.3 | 25.6 | 22.4 | **30.0** | 16.1 | 29.1 |
| 32 KiB, L1 | 119.9 | 119.7 | 40.4 | **175.3** | 136.4 | 23.0 | 136.1 |
| 4 KiB, L2 | 79.0 | 78.1 | 37.2 | **88.4** | 67.8 | 21.7 | 67.6 |
| 64 KiB, L2 | **118.7** | 118.2 | 40.1 | 108.6 | 91.3 | 22.8 | 91.2 |
| 512 KiB, L2 | **123.9** | 123.6 | 40.3 | 111.1 | 92.4 | 23.0 | 93.7 |
| 2 MiB, L2 | 124.1 | **124.3** | 40.4 | 111.8 | 91.2 | 23.0 | 91.6 |
| 2 MiB, DRAM | 47.4 | 47.1 | 37.2 | **48.6** | 45.3 | 22.9 | 45.3 |

This CPU has 1 MiB of L2, so these rows also read L3. lanehash varies between runs, from 111 to
129 GB/s at 512 KiB.

### Xeon Platinum 8581C (Emerald Rapids, AVX-512)

GB/s, higher is better:

| chunk, data | zxh64 | zxh128 | rapidhash | lanehash | XXH3-64 | XXH64 | XXH3-128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 18.4 | 17.6 | 22.4 | 19.9 | **23.2** | 13.9 | 21.1 |
| 32 KiB, L1 | 70.6 | 64.7 | 38.9 | **91.0** | 57.5 | 15.9 | 58.0 |
| 4 KiB, L2 | 52.4 | 51.4 | 31.9 | **55.0** | 45.6 | 15.3 | 44.0 |
| 64 KiB, L2 | 65.2 | **68.8** | 32.5 | 64.5 | 52.8 | 15.3 | 53.3 |
| 512 KiB, L2 | **68.8** | 66.3 | 32.7 | 68.5 | 54.4 | 15.3 | 54.6 |
| 2 MiB, L2 | 67.8 | 66.6 | 31.8 | **68.4** | 54.5 | 15.3 | 54.6 |
| 2 MiB, DRAM | 19.0 | 19.2 | **19.7** | 14.5 | 15.4 | 10.1 | 15.6 |

L2 rows vary between runs: at 512 KiB, 58 to 69 GB/s for zxh64 and 56 to 69 for lanehash. Without
the default software prefetch, zxh64 fell to 49 there, and to 14 on 2 MiB chunks in DRAM.

### EPYC 7B13 (Zen 3, AVX2)

GB/s, higher is better:

| chunk, data | zxh64 | zxh128 | rapidhash | lanehash | XXH3-64 | XXH64 | XXH3-128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 16.9 | 16.8 | 18.7 | 18.2 | **23.3** | 8.7 | 19.0 |
| 32 KiB, L1 | 71.8 | 71.7 | 24.3 | **78.8** | 55.5 | 10.1 | 54.2 |
| 4 KiB, L2 | **51.4** | 50.2 | 23.4 | 49.3 | 47.0 | 9.9 | 44.7 |
| 64 KiB, L2 | **65.0** | 62.2 | 24.2 | 63.7 | 54.2 | 10.1 | 52.5 |
| 512 KiB, L2 | **66.5** | 65.4 | 24.2 | 66.4 | 54.7 | 10.1 | 54.6 |
| 2 MiB, L2 | **66.5** | 65.6 | 24.2 | 66.2 | 54.8 | 10.1 | 55.2 |
| 2 MiB, DRAM | 24.2 | 24.0 | 19.9 | **25.3** | 24.5 | 9.9 | 24.2 |

L2 rows vary between runs: at 512 KiB, 66 to 71 GB/s for zxh64 and 66 to 73 for lanehash.

## Where it does not win

- **Up to about 1 KiB**: often behind rapidhash or XXH3. At 512 bytes, zxh64 takes 14 to 38 % more
  time than XXH3-64.
- **L1 on x86, against lanehash**: up to 9 % behind on Zen 3, 22 % on Emerald Rapids, 32 % on Zen 5.
  XXH3-64 is also ahead on Zen 5, by up to 18 %.
- **L2, against lanehash**: level on Zen 3 and Emerald Rapids, up to 11 % behind on Zen 5 at 4 and
  8 KiB.
- **DRAM**: up to 5 % behind lanehash on Zen 3, 2 % on Zen 5, and 8 % behind rapidhash on
  Emerald Rapids, from 32 KiB.
- **zxh128 against XXH3-128**: up to 18 % behind in L1 on the cloud VMs, 28 % on Apple M3 at 64 bytes.
- **Without SIMD**: 26 GB/s, less than half of rapidhash.

## Streaming

512 KiB given to `zxh_update` in pieces.

![Streaming throughput of zxh64 and XXH3-64 by piece size, on five CPUs](images/bench-stream.svg)

GB/s, higher is better, zxhash / XXH3-64:

| piece | Apple M3 (GCC 15.2) | Neoverse V2 | Zen 5 | Emerald Rapids | Zen 3 |
|---|---:|---:|---:|---:|---:|
| 64 bytes | **16.3** / 13.4 | 10.3 / **11.1** | **21.2** / 19.1 | **15.3** / 14.4 | **11.4** / 8.6 |
| 256 bytes | **22.4** / 21.7 | **16.3** / 15.3 | **26.9** / 23.9 | **21.9** / 16.7 | **19.9** / 18.9 |
| 1 KiB | **34.4** / 33.4 | **24.4** / 22.5 | 37.7 / **52.4** | **31.3** / 30.8 | 28.4 / **34.9** |
| 4 KiB | **70.2** / 40.9 | **41.1** / 27.3 | **71.8** / 69.7 | **50.3** / 43.0 | **50.6** / 47.4 |
| 16 KiB | **94.8** / 43.5 | **49.5** / 28.9 | **98.7** / 83.4 | **62.9** / 46.5 | **62.1** / 51.9 |
| 64 KiB | **104.9** / 44.2 | **52.1** / 29.2 | **112.1** / 88.8 | **67.3** / 49.0 | **65.1** / 53.4 |

## Short keys

Apple M3, median of the runs. "Chained" feeds each hash into the next seed; "independent" does not
wait.

![Nanoseconds per hash of zxh64, XXH3-64 and rapidhash on short keys, Apple M3](images/bench-short.svg)

ns per hash, lower is better:

| length | chained: zxhash | XXH3-64 | rapidhash | independent: zxhash | XXH3-64 | rapidhash |
|---|---:|---:|---:|---:|---:|---:|
| 8 bytes | **4.2** | 7.2 | 4.7 | **1.4** | **1.4** | **1.4** |
| 32 bytes | **4.8** | **4.8** | 5.6 | 2.1 | **1.9** | **1.9** |
| 128 bytes | 7.7 | **6.7** | 8.2 | 4.6 | 5.6 | **4.2** |
| 256 bytes | 12.1 | 19.0 | **11.4** | 10.2 | 10.9 | **6.8** |
| 1 to 64 bytes, random | 5.0 | **4.6** | 6.6 | 2.8 | **2.7** | 3.2 |

## 128-bit results

Apple M3, clang 21, median of the runs. Above 384 bytes, `zxh128` shares the main loop of `zxh64`.

ns per hash, lower is better:

| length | chained: zxh64 | zxh128 | XXH3-128 | independent: zxh64 | zxh128 | XXH3-128 |
|---|---:|---:|---:|---:|---:|---:|
| 16 bytes | **4.2** | 5.3 | 8.3 | **1.4** | 2.0 | 2.4 |
| 32 bytes | **4.8** | 8.4 | 7.6 | **2.1** | 4.7 | 2.8 |
| 64 bytes | **5.8** | 8.2 | 8.3 | **2.9** | 5.7 | 3.9 |
| 128 bytes | **7.6** | 8.2 | 10.0 | **4.7** | 6.0 | 6.2 |
| 256 bytes | **11.8** | 12.3 | 16.6 | **10.2** | 10.8 | 10.7 |
| 512 bytes | 24.0 | 23.3 | **22.3** | **15.0** | 15.5 | 16.0 |
| 4 KiB | **51.6** | 52.2 | 100.8 | **44.2** | 44.6 | 95.1 |
| 512 KiB | **5009** | 5026 | 11678 | 5104 | **5096** | 11704 |
