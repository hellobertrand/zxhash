# Benchmarks

Measured with `make bench`: one core, one hash after the other, each hash seeding the next.
The "L2" rows walk through 2 MiB of data, the "DRAM" rows through 512 MiB. Run it on an idle
machine. It downloads the latest rapidhash and lanehash from their official repositories,
prints the commits used, and needs `xxhash.h` on the system.

lanehash is its C version, v0.5.1 (`d5a8fa7`), which has SSE2, AVX2 and AVX-512 code but no NEON:
on Arm it runs its portable code. xxHash is 0.8.4 on Apple M3 and 0.8.3 on the cloud VMs; XXH3 is
timed without a seed, its fastest form.

## Long inputs

Median GB/s, version 0.1.0, built with `-march=native`.

Apple M3, clang:

| chunk, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh64 | XXH3-128 | zxh128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 28.4 | 11.1 | 24.7 | 12.5 | 21.6 | 23.1 | 21.7 |
| 32 KiB, L1 | 57.2 | 29.4 | 44.4 | 16.5 | 113.0 | 44.4 | 112.6 |
| 4 KiB, L2 | 51.2 | 25.4 | 41.2 | 16.0 | 79.5 | 40.8 | 77.3 |
| 64 KiB, L2 | 57.5 | 29.6 | 44.5 | 16.7 | 106.2 | 44.7 | 105.8 |
| 512 KiB, L2 | 57.5 | 29.7 | 45.0 | 16.7 | 105.8 | 44.8 | 106.5 |
| 2 MiB, L2 | 57.7 | 29.8 | 44.8 | 16.7 | 106.9 | 44.9 | 107.2 |
| 2 MiB, DRAM | 48.4 | 29.0 | 40.8 | 16.4 | 54.4 | 41.3 | 56.4 |

Arm Neoverse V2, cloud VM:

| chunk, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh64 | XXH3-128 | zxh128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 20.0 | 8.3 | 15.5 | 13.0 | 14.9 | 14.8 | 14.4 |
| 32 KiB, L1 | 34.1 | 23.1 | 22.0 | 16.0 | 55.5 | 22.8 | 55.5 |
| 4 KiB, L2 | 28.6 | 19.7 | 19.4 | 14.7 | 38.0 | 19.5 | 37.9 |
| 64 KiB, L2 | 30.7 | 23.4 | 19.6 | 15.2 | 47.5 | 20.0 | 47.8 |
| 512 KiB, L2 | 31.6 | 23.8 | 20.1 | 15.3 | 51.5 | 20.7 | 49.5 |
| 2 MiB, L2 | 31.8 | 24.0 | 20.1 | 15.3 | 52.0 | 20.6 | 49.4 |
| 2 MiB, DRAM | 20.9 | 19.2 | 18.7 | 13.0 | 22.8 | 18.7 | 22.7 |

XXH3 uses its SVE code here, which `-march=native` selects. Its NEON code is faster on this CPU:
XXH3-64 reached 31.3 GB/s at 512 KiB in an earlier build without that option.

No software prefetch on Arm by default. On this CPU, `-DZXH_PREFETCH=6144` took 2 MiB chunks in
DRAM from about 21 to 25 GB/s (rapidhash 20) and 512 KiB chunks in cache from about 48 to 51, but
the same prefetch makes Apple CPUs up to three times slower on data in DRAM.

AMD EPYC 9B45 (Zen 5), cloud VM, AVX-512:

| chunk, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh64 | XXH3-128 | zxh128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 25.7 | 22.5 | 29.8 | 16.2 | 24.6 | 29.0 | 24.4 |
| 32 KiB, L1 | 40.5 | 176.0 | 139.3 | 23.1 | 120.4 | 136.5 | 120.2 |
| 4 KiB, L2 | 37.7 | 89.0 | 69.5 | 21.8 | 79.8 | 69.0 | 79.2 |
| 64 KiB, L2 | 40.3 | 109.4 | 92.3 | 23.0 | 118.8 | 92.4 | 118.3 |
| 512 KiB, L2 | 40.6 | 111.7 | 95.3 | 23.1 | 123.7 | 95.3 | 124.2 |
| 2 MiB, L2 | 40.6 | 112.4 | 96.0 | 23.1 | 124.6 | 96.1 | 125.2 |
| 2 MiB, DRAM | 37.3 | 48.6 | 45.2 | 23.1 | 48.0 | 45.2 | 48.2 |

The "L2" rows walk through 2 MiB, more than the 1 MiB L2 of this CPU. The software prefetch used
with AVX-512 matters here: without it, an earlier version reached 102 GB/s at 512 KiB and 33 in
DRAM. lanehash varies between runs, from 112 to 129 GB/s at 512 KiB: it was slightly ahead of
zxh64 there in an earlier one.

Intel Xeon Platinum 8581C (Emerald Rapids), cloud VM, AVX-512, a single run:

| chunk, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh64 | XXH3-128 | zxh128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 21.9 | 19.5 | 22.6 | 13.6 | 18.0 | 20.6 | 17.1 |
| 32 KiB, L1 | 38.6 | 90.3 | 57.4 | 15.9 | 70.6 | 58.0 | 64.6 |
| 4 KiB, L2 | 31.9 | 55.0 | 45.6 | 15.3 | 52.4 | 44.0 | 51.4 |
| 64 KiB, L2 | 32.5 | 64.5 | 52.8 | 14.6 | 65.2 | 53.3 | 68.8 |
| 512 KiB, L2 | 32.7 | 68.5 | 54.4 | 14.8 | 68.8 | 54.6 | 66.3 |
| 2 MiB, L2 | 31.8 | 68.4 | 54.5 | 14.6 | 67.8 | 54.6 | 66.6 |
| 2 MiB, DRAM | 19.0 | 14.0 | 13.6 | 8.9 | 18.4 | 14.9 | 18.6 |

The "L2" rows walk through 2 MiB, all of the L2 of this CPU, so part of the data may come from L3.
zxh64 and zxh128 differ by up to 10 % either way although they share the main loop: smaller gaps
than that mean little here.

AMD EPYC 7B13 (Zen 3), cloud VM, AVX2:

| chunk, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh64 | XXH3-128 | zxh128 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 18.8 | 18.2 | 23.3 | 8.7 | 16.9 | 19.1 | 16.8 |
| 32 KiB, L1 | 24.3 | 83.4 | 55.6 | 10.1 | 72.4 | 54.3 | 72.4 |
| 4 KiB, L2 | 23.4 | 51.6 | 47.7 | 9.9 | 52.4 | 45.0 | 50.2 |
| 64 KiB, L2 | 24.3 | 69.1 | 54.7 | 10.1 | 69.1 | 53.3 | 64.9 |
| 512 KiB, L2 | 24.3 | 73.1 | 55.6 | 10.1 | 71.1 | 55.1 | 71.3 |
| 2 MiB, L2 | 24.4 | 73.5 | 55.8 | 10.2 | 71.9 | 55.5 | 71.1 |
| 2 MiB, DRAM | 20.5 | 26.1 | 25.3 | 9.9 | 25.1 | 25.4 | 25.0 |

In L2, zxh128 is up to 10 % slower than zxh64 on this CPU between 16 and 256 KiB, although they
share the main loop; elsewhere they are level.

## Where it does not win

- **Inputs up to about 1 KiB**: often slower than rapidhash or XXH3. At 512 bytes, one
  hash after the other, zxh64 takes 4 to 38 % more time than XXH3-64 depending on the CPU.
- **Independent short keys**: level with XXH3 or slower, see the tables below.
- **AVX2 on Zen 3**: up to 14 % behind lanehash in L1 from 2 KiB, 3 % in L2 and 4 % in DRAM.
  XXH3-64 is ahead from 256 bytes to 2 KiB, by up to 28 % at 512 bytes, and level in DRAM.
- **AVX-512 on Zen 5, data in L1**: 14 to 32 % behind lanehash from 1 KiB, up to 17 % behind
  XXH3-64 (512 bytes) and 7 to 14 % from 4 KiB. In L2, 7 to 10 % behind lanehash at 4 and 8 KiB.
- **AVX-512 on Emerald Rapids**: 14 to 22 % behind the best of lanehash and XXH3-64 in L1 from
  512 bytes, level with lanehash in L2 (from 5 % behind to 4 % ahead), and 3 to 9 % behind
  rapidhash in DRAM.
- **zxh128 against XXH3-128**: up to 17 % behind on Emerald Rapids and 16 % on Zen 5 in L1, 12 % on Zen 3 at 512 bytes, 28 %
  on Apple M3 at 64 bytes.
- **Scalar builds** (no SIMD, for example kernel code): 26 GB/s, less than half of rapidhash.
- **Data in DRAM on AMD**: memory is the limit, within 4 % of lanehash from 32 KiB.

## Streaming

Apple M3, gcc 15, 512 KiB given to `zxh_update` in pieces, median GB/s:

| piece | zxhash | XXH3-64 |
|---|---:|---:|
| 64 bytes | 16.3 | 13.4 |
| 256 bytes | 22.4 | 21.7 |
| 1 KiB | 34.4 | 33.4 |
| 4 KiB | 70.2 | 40.9 |
| 16 KiB | 94.8 | 43.5 |
| 64 KiB | 104.9 | 44.2 |

The cloud VMs, zxhash / XXH3-64 (SVE code on Neoverse V2):

| piece | Neoverse V2 | Zen 5 | Emerald Rapids | Zen 3 |
|---|---:|---:|---:|---:|
| 64 bytes | 9.9 / 9.2 | 24.8 / 21.1 | 15.3 / 14.0 | 11.2 / 9.6 |
| 256 bytes | 16.2 / 12.7 | 31.3 / 23.7 | 21.9 / 14.0 | 19.5 / 19.4 |
| 1 KiB | 24.2 / 18.3 | 41.2 / 52.1 | 31.3 / 30.8 | 27.4 / 33.7 |
| 4 KiB | 40.7 / 21.9 | 96.6 / 76.8 | 50.3 / 43.0 | 49.5 / 46.4 |
| 16 KiB | 48.6 / 23.2 | 115.6 / 85.5 | 62.9 / 46.3 | 62.1 / 51.2 |
| 64 KiB | 51.1 / 23.3 | 123.1 / 88.9 | 67.3 / 48.2 | 66.0 / 53.1 |

On Apple M3, zxhash gets about the same with clang, but XXH3 stays at 19 GB/s there from 256 bytes: that
is the compiler, not the algorithm, so these are the gcc figures.

## Short keys

Apple M3, median ns per hash, lower is better. "Chained" feeds each hash into
the next seed, which costs XXH3 a lot above 240 bytes; "independent" does not wait:

| length | chained: XXH3-64 | rapidhash | zxhash | independent: XXH3-64 | rapidhash | zxhash |
|---:|---:|---:|---:|---:|---:|---:|
| 8 | 7.2 | 4.7 | 4.2 | 1.4 | 1.4 | 1.4 |
| 32 | 4.8 | 5.6 | 4.8 | 1.9 | 1.9 | 2.1 |
| 128 | 6.7 | 8.2 | 7.7 | 5.6 | 4.2 | 4.6 |
| 256 | 19.0 | 11.4 | 12.1 | 10.9 | 6.8 | 10.2 |
| random 1 to 64 | 4.6 | 6.6 | 5.0 | 2.7 | 3.2 | 2.8 |

## 128-bit results

Apple M3, clang, median ns per hash. Above 384 bytes, the main loop is shared with `zxh64` and
the difference is within 3 %. Between 17 and 128 bytes the second reduction costs up to 3.6 ns,
more than elsewhere.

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
