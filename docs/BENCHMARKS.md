# Benchmarks

Median GB/s from `make bench`, version 0.1.0: one core, `-march=native`, each hash seeding the next.
Compiled with clang 21 on Apple M3, GCC 14.2 on SpacemiT X60 and Loongson 3C5000L, and
GCC 14.4 on the other machines.

Each row says where the data sits. L1 and L2 are the first two levels of the CPU cache: L1 is the
smallest and fastest, L2 larger and a little slower, both close to the core. "L1" rows walk through
32 KiB of data, "L2" rows through 2 MiB, "DRAM" rows through 512 MiB, too much for any cache, so
they read main memory. Where L2 holds less than 2 MiB, "L2" rows also read L3, the next level.

lanehash is v0.5.1, which has no NEON code. xxHash is 0.8.4; XXH3 is timed without a seed, its fastest form.

## Long inputs

In bold, the fastest hash of each row.

![Throughput of the 64-bit hashes with data in L1, in L2 and in main memory, on six CPUs](images/bench-levels.svg)

![Throughput of the 128-bit hashes with data in L1, in L2 and in main memory, on six CPUs](images/bench-levels-128.svg)

### Apple M3 (NEON)

64-bit hashes, GB/s, higher is better:

| chunk, data | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes, L1 | **33.2** | 28.4 | 11.1 | 24.8 | 12.6 |
| 32 KiB, L1 | **113.0** | 57.7 | 29.5 | 44.7 | 16.7 |
| 4 KiB, L2 | **79.5** | 51.5 | 25.6 | 41.5 | 16.0 |
| 64 KiB, L2 | **107.5** | 57.8 | 29.7 | 44.9 | 16.8 |
| 512 KiB, L2 | **108.9** | 58.2 | 30.0 | 45.0 | 16.8 |
| 2 MiB, L2 | **108.9** | 58.2 | 30.0 | 45.0 | 16.8 |
| 2 MiB, DRAM | **63.1** | 55.1 | 29.8 | 44.7 | 16.8 |

128-bit hashes, GB/s, higher is better:

| chunk, data | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes, L1 | **32.3** | 10.8 | 23.2 |
| 32 KiB, L1 | **112.6** | 29.3 | 44.6 |
| 4 KiB, L2 | **79.0** | 25.1 | 40.9 |
| 64 KiB, L2 | **106.9** | 29.6 | 44.8 |
| 512 KiB, L2 | **108.9** | 29.9 | 45.0 |
| 2 MiB, L2 | **109.3** | 29.9 | 45.1 |
| 2 MiB, DRAM | **63.1** | 29.1 | 44.6 |

### Neoverse V2 (NEON)

64-bit hashes, GB/s, higher is better:

| chunk, data | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes, L1 | **21.9** | 19.9 | 8.3 | 19.4 | 12.9 |
| 32 KiB, L1 | **55.6** | 34.1 | 23.1 | 29.6 | 16.3 |
| 4 KiB, L2 | **38.6** | 28.8 | 19.6 | 25.7 | 15.1 |
| 64 KiB, L2 | **47.0** | 30.8 | 23.3 | 27.6 | 15.5 |
| 512 KiB, L2 | **49.5** | 30.7 | 23.5 | 28.1 | 15.6 |
| 2 MiB, L2 | **51.0** | 31.0 | 23.6 | 28.2 | 15.6 |
| 2 MiB, DRAM | **24.0** | 22.1 | 19.8 | 21.3 | 13.3 |

128-bit hashes, GB/s, higher is better:

| chunk, data | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes, L1 | **21.5** | 7.7 | 17.6 |
| 32 KiB, L1 | **55.5** | 23.7 | 29.6 |
| 4 KiB, L2 | **38.1** | 19.1 | 25.2 |
| 64 KiB, L2 | **46.3** | 23.2 | 27.6 |
| 512 KiB, L2 | **47.5** | 23.6 | 28.1 |
| 2 MiB, L2 | **48.5** | 23.7 | 28.2 |
| 2 MiB, DRAM | **24.0** | 20.0 | 21.3 |

### EPYC 9B45 (Zen 5, AVX-512)

64-bit hashes, GB/s, higher is better:

| chunk, data | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes, L1 | **30.3** | 25.7 | 22.4 | 29.6 | 16.0 |
| 32 KiB, L1 | 120.0 | 40.4 | **174.9** | 138.3 | 23.0 |
| 4 KiB, L2 | 79.6 | 37.5 | **87.2** | 68.7 | 21.7 |
| 64 KiB, L2 | **115.0** | 40.2 | 107.9 | 90.4 | 22.9 |
| 512 KiB, L2 | **122.2** | 40.4 | 109.7 | 92.8 | 23.0 |
| 2 MiB, L2 | **114.1** | 39.8 | 106.2 | 86.3 | 22.5 |
| 2 MiB, DRAM | 44.7 | 33.8 | **45.4** | 43.6 | 22.8 |

128-bit hashes, GB/s, higher is better:

| chunk, data | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes, L1 | **29.7** | 18.3 | 28.7 |
| 32 KiB, L1 | 119.9 | **165.6** | 137.2 |
| 4 KiB, L2 | **79.2** | 71.3 | 68.4 |
| 64 KiB, L2 | **115.9** | 107.1 | 89.3 |
| 512 KiB, L2 | **122.7** | 109.3 | 92.1 |
| 2 MiB, L2 | **114.3** | 104.1 | 87.5 |
| 2 MiB, DRAM | 45.2 | **45.9** | 44.1 |

This CPU has 1 MiB of L2, so these rows also read L3.

### EPYC 7B13 (Zen 3, AVX2)

64-bit hashes, GB/s, higher is better:

| chunk, data | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 19.9 | 18.7 | 18.0 | **23.3** | 8.7 |
| 32 KiB, L1 | 71.1 | 24.3 | **78.1** | 55.3 | 10.1 |
| 4 KiB, L2 | **53.1** | 23.4 | 50.5 | 47.3 | 9.9 |
| 64 KiB, L2 | **66.3** | 24.1 | 65.3 | 54.3 | 10.1 |
| 512 KiB, L2 | **66.6** | 24.2 | 66.2 | 54.3 | 10.1 |
| 2 MiB, L2 | **67.1** | 24.3 | 66.4 | 54.3 | 10.2 |
| 2 MiB, DRAM | 25.3 | 20.6 | **26.3** | 25.3 | 9.9 |

128-bit hashes, GB/s, higher is better:

| chunk, data | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes, L1 | 19.5 | 13.9 | **19.7** |
| 32 KiB, L1 | 70.5 | **77.4** | 55.3 |
| 4 KiB, L2 | **48.5** | 46.3 | 45.1 |
| 64 KiB, L2 | **62.5** | 59.8 | 54.4 |
| 512 KiB, L2 | **65.9** | 65.7 | 54.6 |
| 2 MiB, L2 | **66.0** | 65.6 | 55.5 |
| 2 MiB, DRAM | 25.3 | **26.4** | 25.7 |

### SpacemiT X60 (RVV, 256-bit)

64-bit hashes, GB/s, higher is better:

| chunk, data | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes, L1 | **1.4** | 1.2 | 0.3 | 1.1 | 1.3 |
| 32 KiB, L1 | **3.1** | 1.4 | 0.5 | 1.4 | 1.7 |
| 4 KiB, L2 | **2.3** | 1.4 | 0.5 | 1.4 | 1.6 |
| 64 KiB, L2 | **2.4** | 1.4 | 0.5 | 1.4 | 1.7 |
| 512 KiB, L2 | **2.3** | 1.4 | 0.5 | 1.4 | 1.7 |
| 2 MiB, L2 | **2.4** | 1.4 | 0.5 | 1.4 | 1.7 |
| 2 MiB, DRAM | **2.2** | 1.4 | 0.5 | 1.4 | 1.7 |

128-bit hashes, GB/s, higher is better:

| chunk, data | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes, L1 | **1.4** | 0.3 | 1.0 |
| 32 KiB, L1 | **3.1** | 0.5 | 1.4 |
| 4 KiB, L2 | **2.3** | 0.5 | 1.3 |
| 64 KiB, L2 | **2.5** | 0.5 | 1.4 |
| 512 KiB, L2 | **2.3** | 0.5 | 1.4 |
| 2 MiB, L2 | **2.3** | 0.5 | 1.4 |
| 2 MiB, DRAM | **2.3** | 0.5 | 1.4 |

Built with `-march=rv64gcv_zba_zbb_zvl256b`: GCC 14 has no `-march=native` on RISC-V.

### Loongson 3C5000L (LASX)

64-bit hashes, GB/s, higher is better:

| chunk, data | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes, L1 | **9.7** | **9.7** | 6.3 | 9.2 | 5.7 |
| 32 KiB, L1 | **29.0** | 15.8 | 15.7 | 17.2 | 8.7 |
| 4 KiB, L2 | **18.1** | 12.3 | 11.5 | 14.6 | 8.2 |
| 64 KiB, L2 | **24.5** | 13.0 | 12.7 | 16.0 | 8.7 |
| 512 KiB, L2 | **25.1** | 13.0 | 12.8 | 16.2 | 8.7 |
| 2 MiB, L2 | **25.2** | 13.1 | 12.8 | 16.2 | 8.7 |
| 2 MiB, DRAM | 7.4 | 9.2 | 9.8 | **10.5** | 7.2 |

128-bit hashes, GB/s, higher is better:

| chunk, data | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes, L1 | **9.4** | 5.2 | 7.8 |
| 32 KiB, L1 | **28.9** | 15.5 | 17.2 |
| 4 KiB, L2 | **18.1** | 11.0 | 14.1 |
| 64 KiB, L2 | **24.5** | 12.6 | 16.2 |
| 512 KiB, L2 | **25.1** | 12.7 | 16.3 |
| 2 MiB, L2 | **25.2** | 12.8 | 16.3 |
| 2 MiB, DRAM | 7.5 | 9.8 | **10.4** |

lanehash changes speed from one launch to the next: 5 to 8 GB/s or 13 at 512 KiB in L2. This is a
fast launch. Without `-mlasx`, zxhash uses LSX: 15 GB/s there.

## Where it does not win

- **Up to about 1 KiB**: often behind rapidhash or XXH3. At 512 bytes, zxh64 takes 17 % more time
  than XXH3-64 on Zen 3.
- **L1 on x86, against lanehash**: up to 10 % behind on Zen 3, 31 % on Zen 5. XXH3-64 is
  also ahead on Zen 5, by up to 15 %.
- **L2, against lanehash**: level on Zen 3, up to 9 % behind on Zen 5 at 4 and 8 KiB.
- **DRAM**: up to 4 % behind lanehash on Zen 3, 2 % on Zen 5. On 3C5000L, 30 % behind XXH3,
  and also behind lanehash and rapidhash.
- **zxh128 against lanehash128**: in L1 from 8 KiB, up to 9 % behind on Zen 3 and 28 % on Zen 5
  (from 4 KiB). In DRAM, up to 4 % behind on Zen 3, 2 % on Zen 5.
- **zxh128 against XXH3-128**: up to 13 % behind in L1 on Zen 5. On Apple M3, also behind at 64 bytes
  when hashes are independent: 5.7 ns against 3.9.
- **Without SIMD**: 26 GB/s, less than half of rapidhash.

## Streaming

512 KiB given to `zxh_update` in pieces, timed with the 64-bit hashes. `zxh128` shares the update
function and differs only in the final step, as XXH3-128 does with XXH3-64: on 3C5000L, each pair is
within 1 %.

![Streaming throughput of zxhash and XXH3, 64 and 128-bit, by piece size, on four CPUs](images/bench-stream.svg)

GB/s, higher is better, zxhash / XXH3-64:

| piece | Apple M3 (GCC 15.2) | Neoverse V2 | Zen 5 | Zen 3 | SpacemiT X60 | 3C5000L |
|---|---:|---:|---:|---:|---:|---:|
| 64 bytes | **16.3** / 13.4 | 9.9 / **11.1** | **24.2** / 19.5 | **11.5** / 9.3 | **0.9** / 0.6 | **2.2** / 2.0 |
| 256 bytes | **22.4** / 21.7 | **16.4** / 15.1 | **29.4** / 23.8 | **19.4** / 19.0 | **1.2** / 0.8 | 3.2 / **3.9** |
| 1 KiB | **34.4** / 33.4 | **23.5** / 22.5 | 40.2 / **52.2** | 28.1 / **35.4** | **1.4** / 1.1 | 4.6 / **8.6** |
| 4 KiB | **70.2** / 40.9 | **40.0** / 27.6 | **95.4** / 75.7 | **50.9** / 48.0 | **2.0** / 1.3 | 12.2 / **13.8** |
| 16 KiB | **94.8** / 43.5 | **49.0** / 29.3 | **114.8** / 85.8 | **62.4** / 52.7 | **2.3** / 1.4 | **19.9** / 15.9 |
| 64 KiB | **104.9** / 44.2 | **51.8** / 29.6 | **122.5** / 89.2 | **65.8** / 54.6 | **2.3** / 1.4 | **23.2** / 16.6 |

## Short keys

Apple M3, median of the runs. "Chained" feeds each hash into the next seed; "independent" does not
wait.

ns per hash, lower is better:

| length | chained: zxhash | XXH3-64 | rapidhash | independent: zxhash | XXH3-64 | rapidhash |
|---|---:|---:|---:|---:|---:|---:|
| 8 bytes | **4.2** | 7.2 | 4.7 | **1.4** | **1.4** | **1.4** |
| 32 bytes | **4.8** | **4.8** | 5.6 | 2.1 | **1.9** | **1.9** |
| 128 bytes | 7.7 | **6.7** | 8.2 | 4.6 | 5.6 | **4.2** |
| 256 bytes | 12.1 | 19.0 | **11.4** | 10.2 | 10.9 | **6.8** |
| 1 to 64 bytes, random | 5.0 | **4.6** | 6.6 | 2.8 | **2.7** | 3.2 |

Other machines, GCC 14.4, zxhash / XXH3-64:

| length | chained: Neoverse V2 | Zen 5 | Zen 3 | independent: Neoverse V2 | Zen 5 | Zen 3 |
|---|---:|---:|---:|---:|---:|---:|
| 8 bytes | **4.5** / 7.1 | **3.3** / 5.6 | **4.0** / 6.6 | 2.8 / **2.4** | **1.8** / **1.8** | 2.9 / **2.6** |
| 16 bytes | **4.5** / 6.1 | **3.3** / 5.3 | **4.0** / 6.3 | **2.8** / **2.8** | 1.8 / **1.7** | 2.9 / **2.5** |
| 32 bytes | **6.0** / 6.4 | **4.0** / 5.6 | **4.9** / 6.7 | **3.9** / 4.0 | 2.6 / **2.1** | 4.0 / **3.4** |
| 64 bytes | **7.4** / 7.5 | **5.0** / 5.9 | **6.5** / 7.6 | **5.9** / 6.3 | 4.0 / **3.1** | 6.0 / **4.9** |
| 128 bytes | **11.0** / 11.4 | 7.6 / **7.2** | **10.2** / **10.2** | **9.7** / 11.0 | 6.3 / **5.1** | 9.4 / **8.0** |
| 192 bytes | **14.7** / 17.5 | 10.3 / **10.2** | **14.2** / 17.3 | **13.8** / 17.2 | 9.1 / **8.1** | **13.4** / 13.8 |
| 256 bytes | **15.6** / 18.8 | **11.1** / 13.8 | **16.1** / 16.4 | **13.8** / 13.9 | 8.6 / **6.5** | 15.9 / **10.9** |
| 512 bytes | **22.9** / 25.9 | 16.6 / **16.1** | 25.5 / **20.7** | **21.2** / 22.1 | 13.9 / **7.5** | 25.3 / **14.9** |
| 640 bytes | **26.7** / 29.7 | 19.3 / **16.7** | 29.9 / **22.1** | **24.9** / 26.2 | 16.6 / **8.0** | 29.6 / **18.2** |
| 1 KiB | **41.4** / 41.6 | 24.1 / **20.3** | 35.1 / **27.8** | **36.4** / 38.3 | 13.1 / **10.2** | 29.4 / **25.0** |
| 2 KiB | **60.7** / 76.3 | 32.9 / **31.0** | 49.4 / **46.2** | **55.9** / 73.6 | 21.9 / **18.1** | 44.7 / **43.3** |
| 4 KiB | **94.2** / 144.5 | 47.9 / **43.2** | **75.5** / 81.6 | **88.9** / 142.2 | 37.0 / **30.2** | **70.3** / 78.5 |
| 17 to 64 bytes, random | **6.9** / 7.4 | 6.2 / **5.9** | **6.2** / 7.3 | **6.6** / 7.3 | 6.0 / **4.0** | 5.7 / **4.7** |

## 128-bit results

Apple M3, clang 21, median of the runs. Above 192 bytes, `zxh128` shares the loops of `zxh64`.
In bold, the faster of `zxh128` and XXH3-128; `zxh64` is there for reference.

ns per hash, lower is better:

| length | chained: zxh64 | zxh128 | XXH3-128 | independent: zxh64 | zxh128 | XXH3-128 |
|---|---:|---:|---:|---:|---:|---:|
| 16 bytes | 4.2 | **5.3** | 8.3 | 1.4 | **2.0** | 2.4 |
| 32 bytes | 4.8 | 8.4 | **7.6** | 2.1 | 4.7 | **2.8** |
| 64 bytes | 5.8 | **8.2** | 8.3 | 2.9 | 5.7 | **3.9** |
| 128 bytes | 7.6 | **8.2** | 10.0 | 4.7 | **6.0** | 6.2 |
| 256 bytes | 11.8 | **12.3** | 16.6 | 10.2 | 10.8 | **10.7** |
| 512 bytes | 24.0 | 23.3 | **22.3** | 15.0 | **15.5** | 16.0 |
| 4 KiB | 51.6 | **52.2** | 100.8 | 44.2 | **44.6** | 95.1 |
| 512 KiB | 5009 | **5026** | 11678 | 5104 | **5096** | 11704 |
