# Benchmarks

Median GB/s from `make bench`, version 0.1.0: one core, `-march=native`, each hash seeding the next.
"L2" rows walk through 2 MiB of data, "DRAM" rows through 512 MiB. Tables come from a single run,
except Emerald Rapids: best of three for each figure.

lanehash is v0.5.1 (`d5a8fa7`), which has no NEON code. xxHash is 0.8.4 on Apple M3, 0.8.3 elsewhere;
XXH3 is timed without a seed, its fastest form.

## Long inputs

### Apple M3 (NEON, clang)

| chunk, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh64 | XXH3-128 | zxh128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 28.4 | 11.1 | 24.7 | 12.5 | 21.6 | 23.1 | 21.7 |
| 32 KiB, L1 | 57.2 | 29.4 | 44.4 | 16.5 | 113.0 | 44.4 | 112.6 |
| 4 KiB, L2 | 51.2 | 25.4 | 41.2 | 16.0 | 79.5 | 40.8 | 77.3 |
| 64 KiB, L2 | 57.5 | 29.6 | 44.5 | 16.7 | 106.2 | 44.7 | 105.8 |
| 512 KiB, L2 | 57.5 | 29.7 | 45.0 | 16.7 | 105.8 | 44.8 | 106.5 |
| 2 MiB, L2 | 57.7 | 29.8 | 44.8 | 16.7 | 106.9 | 44.9 | 107.2 |
| 2 MiB, DRAM | 48.4 | 29.0 | 40.8 | 16.4 | 54.4 | 41.3 | 56.4 |

### Neoverse V2 (NEON, cloud VM)

| chunk, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh64 | XXH3-128 | zxh128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 20.0 | 8.3 | 15.5 | 13.0 | 14.9 | 14.8 | 14.4 |
| 32 KiB, L1 | 34.1 | 23.1 | 22.0 | 16.0 | 55.5 | 22.8 | 55.5 |
| 4 KiB, L2 | 28.6 | 19.7 | 19.4 | 14.7 | 38.0 | 19.5 | 37.9 |
| 64 KiB, L2 | 30.7 | 23.4 | 19.6 | 15.2 | 47.5 | 20.0 | 47.8 |
| 512 KiB, L2 | 31.6 | 23.8 | 20.1 | 15.3 | 51.5 | 20.7 | 49.5 |
| 2 MiB, L2 | 31.8 | 24.0 | 20.1 | 15.3 | 52.0 | 20.6 | 49.4 |
| 2 MiB, DRAM | 20.9 | 19.2 | 18.7 | 13.0 | 22.8 | 18.7 | 22.7 |

XXH3 runs its SVE code here; its NEON code is faster, 31.3 GB/s for XXH3-64 at 512 KiB.
`-DZXH_PREFETCH=6144` took zxh64 from about 21 to 25 GB/s in DRAM, but it is off by default on Arm: it
makes Apple CPUs up to three times slower there.

### EPYC 9B45 (Zen 5, AVX-512, cloud VM)

| chunk, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh64 | XXH3-128 | zxh128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 25.7 | 22.5 | 29.8 | 16.2 | 24.6 | 29.0 | 24.4 |
| 32 KiB, L1 | 40.5 | 176.0 | 139.3 | 23.1 | 120.4 | 136.5 | 120.2 |
| 4 KiB, L2 | 37.7 | 89.0 | 69.5 | 21.8 | 79.8 | 69.0 | 79.2 |
| 64 KiB, L2 | 40.3 | 109.4 | 92.3 | 23.0 | 118.8 | 92.4 | 118.3 |
| 512 KiB, L2 | 40.6 | 111.7 | 95.3 | 23.1 | 123.7 | 95.3 | 124.2 |
| 2 MiB, L2 | 40.6 | 112.4 | 96.0 | 23.1 | 124.6 | 96.1 | 125.2 |
| 2 MiB, DRAM | 37.3 | 48.6 | 45.2 | 23.1 | 48.0 | 45.2 | 48.2 |

This CPU has 1 MiB of L2, so these rows also read L3. lanehash varies between runs, from 112 to
129 GB/s at 512 KiB.

### Xeon Platinum 8581C (Emerald Rapids, AVX-512, cloud VM)

| chunk, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh64 | XXH3-128 | zxh128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 22.4 | 19.9 | 23.2 | 13.9 | 18.4 | 21.1 | 17.6 |
| 32 KiB, L1 | 38.9 | 91.0 | 57.5 | 15.9 | 70.6 | 58.0 | 64.7 |
| 4 KiB, L2 | 31.9 | 55.0 | 45.6 | 15.3 | 52.4 | 44.0 | 51.4 |
| 64 KiB, L2 | 32.5 | 64.5 | 52.8 | 15.3 | 65.2 | 53.3 | 68.8 |
| 512 KiB, L2 | 32.7 | 68.5 | 54.4 | 15.3 | 68.8 | 54.6 | 66.3 |
| 2 MiB, L2 | 31.8 | 68.4 | 54.5 | 15.3 | 67.8 | 54.6 | 66.6 |
| 2 MiB, DRAM | 19.7 | 14.5 | 15.4 | 10.1 | 19.0 | 15.6 | 19.2 |

L2 rows vary between runs: at 512 KiB, 58 to 69 GB/s for zxh64 and 56 to 69 for lanehash. Without
the default software prefetch, zxh64 fell to 49 there, and to 14 on 2 MiB chunks in DRAM.

### EPYC 7B13 (Zen 3, AVX2, cloud VM)

| chunk, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh64 | XXH3-128 | zxh128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 18.8 | 18.2 | 23.3 | 8.7 | 16.9 | 19.1 | 16.8 |
| 32 KiB, L1 | 24.3 | 83.4 | 55.6 | 10.1 | 72.4 | 54.3 | 72.4 |
| 4 KiB, L2 | 23.4 | 51.6 | 47.7 | 9.9 | 52.4 | 45.0 | 50.2 |
| 64 KiB, L2 | 24.3 | 69.1 | 54.7 | 10.1 | 69.1 | 53.3 | 64.9 |
| 512 KiB, L2 | 24.3 | 73.1 | 55.6 | 10.1 | 71.1 | 55.1 | 71.3 |
| 2 MiB, L2 | 24.4 | 73.5 | 55.8 | 10.2 | 71.9 | 55.5 | 71.1 |
| 2 MiB, DRAM | 20.5 | 26.1 | 25.3 | 9.9 | 25.1 | 25.4 | 25.0 |

## Where it does not win

- **Up to about 1 KiB**: often behind rapidhash or XXH3. At 512 bytes, zxh64 takes 4 to 38 % more
  time than XXH3-64.
- **L1 on x86, against lanehash**: up to 14 % behind on Zen 3, 22 % on Emerald Rapids, 32 % on Zen 5.
  XXH3-64 is also ahead on Zen 5, by up to 17 %.
- **L2, against lanehash**: 3 % behind on Zen 3, level on Emerald Rapids, up to 10 % behind on Zen 5
  at 4 and 8 KiB.
- **DRAM**: up to 4 % behind lanehash on Zen 3 and 8 % behind rapidhash on Emerald Rapids, from 32 KiB.
- **zxh128 against XXH3-128**: up to 17 % behind in L1 on x86, 28 % on Apple M3 at 64 bytes.
- **Without SIMD**: 26 GB/s, less than half of rapidhash.

## Streaming

512 KiB given to `zxh_update` in pieces, zxhash / XXH3-64:

| piece | Apple M3 (gcc) | Neoverse V2 | Zen 5 | Emerald Rapids | Zen 3 |
|---|---:|---:|---:|---:|---:|
| 64 bytes | 16.3 / 13.4 | 9.9 / 9.2 | 24.8 / 21.1 | 15.3 / 14.4 | 11.2 / 9.6 |
| 256 bytes | 22.4 / 21.7 | 16.2 / 12.7 | 31.3 / 23.7 | 21.9 / 16.7 | 19.5 / 19.4 |
| 1 KiB | 34.4 / 33.4 | 24.2 / 18.3 | 41.2 / 52.1 | 31.3 / 30.8 | 27.4 / 33.7 |
| 4 KiB | 70.2 / 40.9 | 40.7 / 21.9 | 96.6 / 76.8 | 50.3 / 43.0 | 49.5 / 46.4 |
| 16 KiB | 94.8 / 43.5 | 48.6 / 23.2 | 115.6 / 85.5 | 62.9 / 46.5 | 62.1 / 51.2 |
| 64 KiB | 104.9 / 44.2 | 51.1 / 23.3 | 123.1 / 88.9 | 67.3 / 49.0 | 66.0 / 53.1 |

Up to 1 KiB, Emerald Rapids is unstable: zxhash ranged from 8.7 to 15.3 at 64 bytes, and XXH3 was
ahead in some runs. On Apple M3, clang limits streaming XXH3 to 19 GB/s, hence gcc.

## Short keys

Apple M3, median ns per hash, lower is better. "Chained" feeds each hash into the next seed;
"independent" does not wait:

| length | chained: XXH3-64 | rapidhash | zxhash | independent: XXH3-64 | rapidhash | zxhash |
|---:|---:|---:|---:|---:|---:|---:|
| 8 | 7.2 | 4.7 | 4.2 | 1.4 | 1.4 | 1.4 |
| 32 | 4.8 | 5.6 | 4.8 | 1.9 | 1.9 | 2.1 |
| 128 | 6.7 | 8.2 | 7.7 | 5.6 | 4.2 | 4.6 |
| 256 | 19.0 | 11.4 | 12.1 | 10.9 | 6.8 | 10.2 |
| random 1 to 64 | 4.6 | 6.6 | 5.0 | 2.7 | 3.2 | 2.8 |

## 128-bit results

Apple M3, clang, median ns per hash. Above 384 bytes, `zxh128` shares the main loop of `zxh64`:

| length | chained: zxh64 | zxh128 | XXH3-128 | independent: zxh64 | zxh128 | XXH3-128 |
|---:|---:|---:|---:|---:|---:|---:|
| 16 | 4.2 | 5.3 | 8.3 | 1.4 | 2.0 | 2.4 |
| 32 | 4.8 | 8.4 | 7.6 | 2.1 | 4.7 | 2.8 |
| 64 | 5.8 | 8.2 | 8.3 | 2.9 | 5.7 | 3.9 |
| 128 | 7.6 | 8.2 | 10.0 | 4.7 | 6.0 | 6.2 |
| 256 | 11.8 | 12.3 | 16.6 | 10.2 | 10.8 | 10.7 |
| 512 | 24.0 | 23.3 | 22.3 | 15.0 | 15.5 | 16.0 |
| 4096 | 51.6 | 52.2 | 100.8 | 44.2 | 44.6 | 95.1 |
| 524288 | 5009 | 5026 | 11678 | 5104 | 5096 | 11704 |
