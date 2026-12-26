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
| 512 bytes, L1 | **33.1** | 28.5 | 11.1 | 24.8 | 12.7 |
| 32 KiB, L1 | **113.0** | 57.5 | 29.4 | 44.5 | 16.6 |
| 4 KiB, L2 | **78.8** | 50.8 | 25.6 | 41.2 | 16.0 |
| 64 KiB, L2 | **105.5** | 57.4 | 29.5 | 44.7 | 16.7 |
| 512 KiB, L2 | **108.6** | 57.8 | 29.8 | 44.8 | 16.7 |
| 2 MiB, L2 | **107.2** | 57.7 | 29.8 | 44.9 | 16.6 |
| 2 MiB, DRAM | **57.5** | 52.7 | 29.3 | 42.3 | 16.5 |

128-bit hashes, GB/s, higher is better:

| chunk, data | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes, L1 | **33.4** | 10.5 | 23.1 |
| 32 KiB, L1 | **113.0** | 29.3 | 44.2 |
| 4 KiB, L2 | **79.0** | 25.2 | 40.7 |
| 64 KiB, L2 | **105.2** | 29.6 | 44.6 |
| 512 KiB, L2 | **108.9** | 29.8 | 44.9 |
| 2 MiB, L2 | **107.5** | 29.9 | 44.9 |
| 2 MiB, DRAM | **59.2** | 29.3 | 42.9 |

### Neoverse V2 (NEON)

64-bit hashes, GB/s, higher is better:

| chunk, data | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes, L1 | **21.9** | 19.9 | 8.3 | 19.4 | 12.9 |
| 32 KiB, L1 | **55.5** | 34.1 | 23.1 | 29.6 | 16.2 |
| 4 KiB, L2 | **37.2** | 28.3 | 19.3 | 25.6 | 15.1 |
| 64 KiB, L2 | **44.6** | 29.9 | 22.8 | 27.1 | 15.4 |
| 512 KiB, L2 | **49.7** | 30.8 | 23.5 | 28.0 | 15.4 |
| 2 MiB, L2 | **53.1** | 31.7 | 24.2 | 28.1 | 15.6 |
| 2 MiB, DRAM | **23.1** | 21.2 | 19.4 | 20.6 | 13.3 |

128-bit hashes, GB/s, higher is better:

| chunk, data | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes, L1 | **20.1** | 7.7 | 17.6 |
| 32 KiB, L1 | **55.5** | 23.7 | 29.5 |
| 4 KiB, L2 | **37.1** | 18.9 | 25.2 |
| 64 KiB, L2 | **45.3** | 22.7 | 27.3 |
| 512 KiB, L2 | **47.8** | 23.6 | 27.9 |
| 2 MiB, L2 | **49.1** | 23.8 | 28.0 |
| 2 MiB, DRAM | **23.1** | 19.5 | 20.6 |

### EPYC 9B45 (Zen 5, AVX-512)

64-bit hashes, GB/s, higher is better:

| chunk, data | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes, L1 | **30.2** | 25.7 | 22.4 | 29.7 | 16.1 |
| 32 KiB, L1 | 120.0 | 40.3 | **175.0** | 137.3 | 23.0 |
| 4 KiB, L2 | 83.1 | 38.0 | **94.1** | 73.9 | 21.7 |
| 64 KiB, L2 | 112.5 | 40.3 | **114.4** | 91.9 | 23.0 |
| 512 KiB, L2 | 123.9 | 40.7 | **127.5** | 98.7 | 23.0 |
| 2 MiB, L2 | 124.6 | 40.6 | **128.6** | 99.1 | 23.0 |
| 2 MiB, DRAM | 46.3 | 36.1 | **46.4** | 43.3 | 22.7 |

128-bit hashes, GB/s, higher is better:

| chunk, data | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes, L1 | 26.1 | 18.3 | **28.7** |
| 32 KiB, L1 | 119.7 | **161.6** | 137.1 |
| 4 KiB, L2 | **82.7** | 73.3 | 72.9 |
| 64 KiB, L2 | 113.7 | **117.4** | 95.1 |
| 512 KiB, L2 | 123.3 | **127.6** | 98.9 |
| 2 MiB, L2 | 124.1 | **128.8** | 99.6 |
| 2 MiB, DRAM | 45.5 | **45.6** | 43.1 |

This CPU has 1 MiB of L2, so these rows also read L3.

### EPYC 7B13 (Zen 3, AVX2)

64-bit hashes, GB/s, higher is better:

| chunk, data | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 19.7 | 18.6 | 17.9 | **22.7** | 8.6 |
| 32 KiB, L1 | 70.9 | 24.1 | **83.0** | 55.3 | 10.1 |
| 4 KiB, L2 | **52.8** | 23.2 | 50.6 | 47.1 | 9.8 |
| 64 KiB, L2 | **66.8** | 24.0 | 65.9 | 54.1 | 10.1 |
| 512 KiB, L2 | **68.8** | 24.0 | 68.6 | 55.1 | 10.1 |
| 2 MiB, L2 | **69.1** | 24.1 | 68.9 | 55.2 | 10.1 |
| 2 MiB, DRAM | 25.4 | 20.7 | **26.4** | 25.4 | 9.9 |

128-bit hashes, GB/s, higher is better:

| chunk, data | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes, L1 | 17.7 | 13.8 | **19.0** |
| 32 KiB, L1 | 70.7 | **81.5** | 54.9 |
| 4 KiB, L2 | **48.8** | 46.4 | 45.6 |
| 64 KiB, L2 | 60.7 | **61.4** | 53.4 |
| 512 KiB, L2 | **65.5** | 63.9 | 54.5 |
| 2 MiB, L2 | 64.8 | **65.0** | 54.9 |
| 2 MiB, DRAM | 25.4 | **26.5** | 25.6 |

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

- **Up to about 1 KiB**: often behind rapidhash or XXH3. At 512 bytes, zxh64 takes 15 % more time
  than XXH3-64 on Zen 3. When hashes are independent, the gap is widest on Zen 5: twice the time at
  640 bytes.
- **L1 on x86, against lanehash**: up to 15 % behind on Zen 3, 31 % on Zen 5. XXH3-64 is
  also ahead on Zen 5, by up to 15 %.
- **L2, against lanehash**: level on Zen 3. On Zen 5, up to 12 % behind at 4 and 8 KiB, 2 to 5 % above.
- **DRAM**: up to 4 % behind lanehash on Zen 3, level on Zen 5. On 3C5000L, 30 % behind XXH3,
  and also behind lanehash and rapidhash.
- **zxh128 against lanehash128**: in L1 from 8 KiB, up to 13 % behind on Zen 3 and 26 % on Zen 5.
  In L2, up to 5 % behind on Zen 5. In DRAM, up to 6 % behind on Zen 3.
- **zxh128 against XXH3-128**: up to 13 % behind in L1 on Zen 5, 7 % on Zen 3 at 512 bytes and 1 KiB.
- **Without SIMD**: 26 GB/s, less than half of rapidhash.

## Streaming

512 KiB given to `zxh_update` in pieces, timed with the 64-bit hashes. `zxh128` shares the update
function and differs only in the final step, as XXH3-128 does with XXH3-64: on 3C5000L, each pair is
within 1 %.

![Streaming throughput of zxhash and XXH3, 64 and 128-bit, by piece size, on four CPUs](images/bench-stream.svg)

GB/s, higher is better, zxhash / XXH3-64:

| piece | Apple M3 (GCC 15.2) | Neoverse V2 | Zen 5 | Zen 3 | SpacemiT X60 | 3C5000L |
|---|---:|---:|---:|---:|---:|---:|
| 64 bytes | **16.3** / 13.4 | 9.3 / **11.0** | **24.4** / 18.7 | **11.4** / 9.2 | **0.9** / 0.6 | **2.2** / 2.0 |
| 256 bytes | **22.4** / 21.7 | **16.1** / 15.1 | **31.2** / 23.9 | **19.6** / 18.7 | **1.2** / 0.8 | 3.2 / **3.9** |
| 1 KiB | **34.4** / 33.4 | **23.7** / 22.2 | 41.2 / **52.3** | 27.3 / **34.2** | **1.4** / 1.1 | 4.6 / **8.6** |
| 4 KiB | **70.2** / 40.9 | **39.1** / 27.0 | **96.0** / 76.0 | **49.0** / 45.3 | **2.0** / 1.3 | 12.2 / **13.8** |
| 16 KiB | **94.8** / 43.5 | **47.1** / 28.7 | **115.6** / 85.8 | **60.3** / 49.4 | **2.3** / 1.4 | **19.9** / 15.9 |
| 64 KiB | **104.9** / 44.2 | **49.7** / 28.9 | **122.8** / 89.2 | **62.8** / 51.5 | **2.3** / 1.4 | **23.2** / 16.6 |

## Short keys

Median of the runs. "Chained" feeds each hash into the next seed; "independent" does not wait.

ns per hash on Apple M3, lower is better:

| length | chained: zxh64 | XXH3-64 | rapidhash | independent: zxh64 | XXH3-64 | rapidhash |
|---|---:|---:|---:|---:|---:|---:|
| 8 bytes | **3.6** | 6.2 | 4.3 | **1.3** | 1.5 | **1.3** |
| 32 bytes | **4.2** | 5.2 | 5.3 | 2.0 | **1.9** | **1.9** |
| 64 bytes | **5.1** | 6.0 | 7.9 | 2.9 | 3.0 | **2.6** |
| 128 bytes | **7.2** | 7.8 | 7.9 | 4.8 | 5.1 | **4.2** |
| 256 bytes | **10.5** | 15.4 | 11.3 | 7.3 | 8.5 | **6.7** |
| 512 bytes | **15.1** | 20.4 | 17.8 | **11.5** | 13.8 | 11.8 |
| 1 to 64 bytes, random | **4.8** | 6.0 | 6.0 | **2.6** | **2.6** | 3.1 |

Other machines, GCC 14.4, zxh64 / XXH3-64:

| length | chained: Neoverse V2 | Zen 5 | Zen 3 | independent: Neoverse V2 | Zen 5 | Zen 3 |
|---|---:|---:|---:|---:|---:|---:|
| 8 bytes | **4.5** / 7.1 | **3.3** / 5.6 | **4.0** / 6.6 | 2.8 / **2.4** | 1.9 / **1.8** | 2.9 / **2.6** |
| 16 bytes | **4.5** / 6.1 | **3.3** / 5.3 | **4.0** / 6.3 | **2.8** / **2.8** | 1.9 / **1.6** | 2.9 / **2.5** |
| 32 bytes | **6.0** / 6.4 | **3.9** / 5.6 | **4.9** / 6.7 | **3.9** / 4.0 | 2.6 / **2.1** | 4.3 / **3.5** |
| 64 bytes | **7.4** / 7.5 | **5.0** / 5.9 | **6.7** / 7.6 | **5.9** / 6.3 | 4.0 / **3.1** | 6.1 / **4.9** |
| 128 bytes | **11.1** / 11.4 | 7.6 / **7.2** | 10.4 / **10.2** | **9.7** / 11.1 | 6.3 / **5.1** | 9.7 / **8.0** |
| 192 bytes | **14.7** / 17.5 | **10.2** / **10.2** | **14.6** / 17.3 | **13.7** / 17.2 | 9.1 / **8.1** | **13.8** / **13.8** |
| 256 bytes | **15.5** / 18.8 | **11.1** / 13.8 | **16.2** / 16.3 | **13.8** / 13.9 | 8.6 / **6.5** | 16.2 / **10.9** |
| 512 bytes | **22.9** / 25.9 | 16.5 / **16.1** | 25.4 / **20.8** | **21.2** / 22.1 | 13.9 / **7.5** | 25.0 / **15.0** |
| 640 bytes | **26.7** / 29.8 | 19.3 / **16.7** | 30.1 / **22.5** | **25.0** / 26.2 | 16.7 / **8.1** | 29.4 / **18.3** |
| 1 KiB | **41.4** / 41.8 | 24.1 / **20.4** | 35.7 / **27.8** | **36.4** / 38.3 | 13.1 / **10.1** | 31.0 / **25.0** |
| 2 KiB | **60.7** / 76.5 | 32.9 / **30.9** | 49.9 / **46.3** | **55.7** / 73.7 | 21.9 / **18.4** | 45.0 / **43.4** |
| 4 KiB | **94.2** / 144.9 | 47.9 / **43.3** | **74.8** / 81.4 | **89.1** / 142.3 | 37.0 / **30.1** | **70.6** / 78.5 |
| 17 to 64 bytes, random | **6.9** / 7.4 | 6.0 / **5.9** | **6.2** / 7.4 | **6.7** / 7.3 | 5.7 / **4.2** | 5.8 / **4.7** |

## 128-bit results

Up to 640 bytes, `zxh128` also sums the words, which `zxh64` does not. In bold, the faster of
`zxh128` and XXH3-128; `zxh64` is there for reference.

ns per hash on Apple M3, lower is better:

| length | chained: zxh64 | zxh128 | XXH3-128 | independent: zxh64 | zxh128 | XXH3-128 |
|---|---:|---:|---:|---:|---:|---:|
| 16 bytes | 3.7 | **4.4** | 7.3 | 1.4 | **2.0** | 2.4 |
| 32 bytes | 4.2 | **4.8** | 6.8 | 2.0 | 2.9 | **2.8** |
| 64 bytes | 5.1 | **5.8** | 7.6 | 2.9 | **3.9** | **3.9** |
| 128 bytes | 7.2 | **7.8** | 9.6 | 4.8 | **6.0** | 6.2 |
| 256 bytes | 10.5 | **11.3** | 16.2 | 7.3 | **8.8** | 10.7 |
| 512 bytes | 15.1 | **15.8** | 21.9 | 11.5 | **14.2** | 16.0 |
| 4 KiB | 51.2 | **51.7** | 100.3 | 44.2 | **44.6** | 95.4 |
| 512 KiB | 5009 | **5026** | 11678 | 5104 | **5096** | 11704 |

Other machines, GCC 14.4, zxh128 / XXH3-128:

| length | chained: Neoverse V2 | Zen 5 | Zen 3 | independent: Neoverse V2 | Zen 5 | Zen 3 |
|---|---:|---:|---:|---:|---:|---:|
| 8 bytes | **5.2** / 6.8 | **3.7** / 6.1 | **4.6** / 7.2 | 3.7 / **3.3** | 2.7 / **2.2** | **4.3** / 4.6 |
| 16 bytes | **5.2** / 8.5 | **3.7** / 7.0 | **4.6** / 8.6 | **3.7** / 4.4 | **2.7** / 2.8 | **4.3** / 4.9 |
| 32 bytes | **6.3** / 8.6 | **4.3** / 7.4 | **6.4** / 8.7 | **5.1** / 6.1 | 3.8 / **3.7** | 6.4 / **6.1** |
| 64 bytes | **8.2** / 9.6 | **5.6** / 7.9 | **8.7** / 10.7 | **7.4** / 8.7 | 5.3 / **4.8** | 8.7 / **7.9** |
| 128 bytes | **12.0** / 14.3 | **8.1** / 9.7 | **12.4** / 13.6 | **11.5** / 14.1 | 7.8 / **7.2** | 12.3 / **12.0** |
| 192 bytes | **16.5** / 23.5 | **12.1** / 14.8 | **17.6** / 21.2 | **16.1** / 22.9 | 11.8 / **11.7** | **17.2** / 19.5 |
| 256 bytes | **16.0** / 21.4 | **12.5** / 14.3 | **19.4** / 21.4 | **16.0** / 20.2 | 12.3 / **11.2** | 20.0 / **18.7** |
| 512 bytes | **24.9** / 28.8 | 18.3 / **16.6** | 28.6 / **25.8** | **25.2** / 27.6 | 18.2 / **12.9** | 28.5 / **22.8** |
| 640 bytes | **29.7** / 32.6 | 21.4 / **17.4** | 34.1 / **27.5** | **30.1** / 31.5 | 21.3 / **13.6** | 33.6 / **24.5** |
| 1 KiB | **42.0** / 44.8 | 24.3 / **20.9** | 35.5 / **33.3** | **37.4** / 43.6 | **14.6** / 15.7 | 32.5 / **30.4** |
| 2 KiB | **62.3** / 79.3 | 33.1 / **32.0** | 51.3 / **50.0** | **57.4** / 78.7 | 21.8 / **21.3** | **46.0** / 48.1 |
| 4 KiB | **94.3** / 148.0 | 48.1 / **43.5** | **76.0** / 86.1 | **89.8** / 147.6 | 36.8 / **33.1** | **70.6** / 83.7 |
| 17 to 64 bytes, random | **8.0** / 9.5 | **6.4** / 7.8 | **8.2** / 10.2 | **8.0** / 9.3 | 6.2 / **5.2** | 8.2 / **7.6** |
