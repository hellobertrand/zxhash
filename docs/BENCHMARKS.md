# Benchmarks

Median GB/s from `make bench`, version 0.1.0: one core, `-march=native`, each hash seeding the next.
Compiled with clang 21 on Apple M3, GCC 14.2 on SpacemiT X60 and Loongson 3C5000L, and
GCC 14.4 on the other machines.

The chunks are read in turn from 2 MiB of data already in the CPU cache, except in the rows
"from memory".

lanehash is v0.5.1, which has no NEON code. xxHash is 0.8.4; XXH3 is timed without a seed,
its fastest form for long inputs; `make bench` gives it one up to 240 bytes.

SpacemiT X60 was measured before the last change of the formula,
and so were the rows above 640 bytes of Zen 5 in the tables of short keys.

## Long inputs

In bold, the fastest hash of each row.

![Throughput of the 64-bit hashes on chunks of 512 bytes, 4 KiB and 512 KiB, on six CPUs](images/bench-sizes.svg)

![Throughput of the 128-bit hashes on chunks of 512 bytes, 4 KiB and 512 KiB, on six CPUs](images/bench-sizes-128.svg)

### Apple M3 (NEON)

64-bit hashes, GB/s, higher is better:

| chunk | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes | **33.1** | 28.2 | 11.1 | 24.7 | 12.6 |
| 4 KiB | **58.8** | 51.2 | 25.5 | 41.2 | 15.9 |
| 512 KiB | **78.6** | 57.6 | 29.7 | 44.9 | 16.7 |
| 2 MiB, from memory | **52.3** | 47.4 | 29.1 | 41.4 | 16.5 |

128-bit hashes, GB/s, higher is better:

| chunk | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes | **31.8** | 10.4 | 22.3 |
| 4 KiB | **58.2** | 25.0 | 40.4 |
| 512 KiB | **78.6** | 29.7 | 44.9 |
| 2 MiB, from memory | **55.4** | 29.1 | 42.2 |

### Neoverse V2 (SVE2)

64-bit hashes, GB/s, higher is better:

| chunk | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes | **21.6** | 19.9 | 8.3 | 19.0 | 13.0 |
| 4 KiB | **40.6** | 29.7 | 20.1 | 26.6 | 15.7 |
| 512 KiB | **53.4** | 31.9 | 24.4 | 28.3 | 16.0 |
| 2 MiB, from memory | **24.3** | 22.4 | 20.1 | 21.6 | 13.0 |

128-bit hashes, GB/s, higher is better:

| chunk | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes | **19.4** | 7.6 | 17.2 |
| 4 KiB | **40.3** | 19.3 | 26.2 |
| 512 KiB | **50.8** | 24.4 | 28.4 |
| 2 MiB, from memory | **24.3** | 20.1 | 21.6 |

### EPYC 9B45 (Zen 5, AVX-512)

64-bit hashes, GB/s, higher is better:

| chunk | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes | **30.2** | 25.4 | 22.3 | 29.5 | 15.9 |
| 4 KiB | 90.0 | 37.6 | **92.6** | 71.5 | 21.6 |
| 512 KiB | **126.7** | 40.4 | 111.2 | 97.0 | 23.0 |
| 2 MiB, from memory | **48.8** | 37.4 | **48.8** | 46.2 | 23.1 |

128-bit hashes, GB/s, higher is better:

| chunk | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes | 25.7 | 18.1 | **28.4** |
| 4 KiB | **86.6** | 71.6 | 72.3 |
| 512 KiB | **126.7** | 111.8 | 97.2 |
| 2 MiB, from memory | **49.0** | 48.9 | 46.2 |

### EPYC 7B13 (Zen 3, AVX2)

64-bit hashes, GB/s, higher is better:

| chunk | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes | 19.9 | 19.0 | 17.9 | **22.3** | 8.7 |
| 4 KiB | **58.8** | 23.5 | 50.6 | 47.6 | 9.9 |
| 512 KiB | **76.6** | 24.2 | 69.7 | 55.3 | 10.1 |
| 2 MiB, from memory | 22.3 | 17.6 | **22.6** | 21.7 | 9.9 |

128-bit hashes, GB/s, higher is better:

| chunk | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes | 17.5 | 13.7 | **19.3** |
| 4 KiB | **56.3** | 46.3 | 44.9 |
| 512 KiB | **72.8** | 68.4 | 54.2 |
| 2 MiB, from memory | 22.4 | **22.6** | 21.3 |

### SpacemiT X60 (RVV, 256-bit)

64-bit hashes, GB/s, higher is better:

| chunk | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes | **1.4** | 1.2 | 0.3 | 1.1 | 1.3 |
| 4 KiB | **1.7** | 1.3 | 0.5 | 1.4 | 1.6 |
| 512 KiB | **2.2** | 1.4 | 0.5 | 1.4 | 1.7 |
| 2 MiB, from memory | **2.1** | 1.4 | 0.5 | 1.4 | 1.7 |

128-bit hashes, GB/s, higher is better:

| chunk | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes | **1.2** | 0.3 | 1.0 |
| 4 KiB | **1.9** | 0.5 | 1.3 |
| 512 KiB | **2.2** | 0.5 | 1.4 |
| 2 MiB, from memory | **2.1** | 0.5 | 1.4 |

Built with `-march=rv64gcv_zba_zbb_zvl256b`: GCC 14 has no `-march=native` on RISC-V.

### Loongson 3C5000L (LASX)

64-bit hashes, GB/s, higher is better:

| chunk | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes | 8.6 | 8.8 | 5.7 | **9.1** | 5.2 |
| 4 KiB | **20.2** | 12.3 | 11.5 | 14.9 | 8.2 |
| 512 KiB | **25.5** | 13.0 | 12.8 | 15.7 | 8.7 |
| 2 MiB, from memory | 7.2 | 9.0 | 9.7 | **10.2** | 7.2 |

128-bit hashes, GB/s, higher is better:

| chunk | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes | 5.3 | 4.8 | **7.6** |
| 4 KiB | **19.5** | 11.0 | 14.2 |
| 512 KiB | **25.5** | 12.8 | 16.3 |
| 2 MiB, from memory | 7.3 | 9.7 | **10.2** |

lanehash changes speed from one launch to the next, 8 or 13 GB/s at 512 KiB, and so does zxhash in
streaming, 5 or 9 GB/s with pieces of 1 KiB: these are the fast launches. Without `-mlasx`, zxhash uses LSX: 15 GB/s there.

## Where it does not win

- **Below 4 KiB**, rapidhash or XXH3 is often faster, mostly on x86.
- **From 4 KiB**, lanehash or XXH3 can be faster on x86 and on 3C5000L.
- **Without SIMD**, rapidhash is more than twice as fast.

## Streaming

512 KiB given to `zxh_update` in pieces, timed with the 64-bit hashes. `zxh128` shares the update
function and differs only in the final step, as XXH3-128 does with XXH3-64: on 3C5000L, each pair is
within 1 %.

![Streaming throughput of zxhash and XXH3, 64 and 128-bit, by piece size, on four CPUs](images/bench-stream.svg)

GB/s, higher is better, zxhash / XXH3-64:

| piece | Apple M3 (GCC 15.2) | Neoverse V2 | Zen 5 | Zen 3 | SpacemiT X60 | 3C5000L |
|---|---:|---:|---:|---:|---:|---:|
| 64 bytes | **15.8** / 13.5 | 10.0 / **11.0** | **20.5** / 18.3 | **11.6** / 9.1 | **0.9** / 0.6 | **2.5** / 2.0 |
| 256 bytes | 20.3 / **21.6** | **17.0** / 15.2 | **28.3** / 23.7 | **20.6** / 18.9 | **1.3** / 0.8 | **4.8** / 3.7 |
| 1 KiB | 30.1 / **33.4** | **26.2** / 22.5 | 38.6 / **51.7** | 29.7 / **35.6** | **1.2** / 1.1 | **9.2** / 8.6 |
| 4 KiB | **56.7** / 40.9 | **49.4** / 27.6 | **77.2** / 75.5 | **52.7** / 47.4 | **2.2** / 1.3 | **17.9** / 13.8 |
| 16 KiB | **71.7** / 43.1 | **63.8** / 29.2 | **118.0** / 85.0 | **68.1** / 51.0 | **2.5** / 1.4 | **23.1** / 15.9 |
| 64 KiB | **75.6** / 44.2 | **68.8** / 29.6 | **138.1** / 88.9 | **73.0** / 52.8 | **2.3** / 1.4 | **24.5** / 16.6 |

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
| 1 KiB | **39.7** / 41.6 | 24.1 / **20.4** | 32.3 / **27.6** | **36.6** / 38.3 | 13.1 / **10.1** | 26.7 / **25.0** |
| 2 KiB | **58.6** / 76.3 | 32.9 / **30.9** | **43.2** / 45.8 | **55.8** / 73.8 | 21.9 / **18.4** | **36.1** / 42.8 |
| 4 KiB | **89.5** / 144.6 | 47.9 / **43.3** | **62.1** / 80.6 | **86.5** / 142.1 | 37.0 / **30.1** | **54.6** / 77.6 |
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
| 4 KiB | 68.9 | **69.9** | 100.3 | 61.5 | **62.0** | 95.2 |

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
| 1 KiB | **40.1** / 44.7 | 24.3 / **20.9** | **32.4** / 33.4 | **37.3** / 43.6 | **14.6** / 15.7 | **29.4** / 30.5 |
| 2 KiB | **59.2** / 79.2 | 33.1 / **32.0** | **43.3** / 51.1 | **56.3** / 78.7 | 21.8 / **21.3** | **40.6** / 48.2 |
| 4 KiB | **90.3** / 147.8 | 48.1 / **43.5** | **61.4** / 86.2 | **88.1** / 147.1 | 36.8 / **33.1** | **59.1** / 83.3 |
| 17 to 64 bytes, random | **8.0** / 9.5 | **6.4** / 7.8 | **8.2** / 10.2 | **8.0** / 9.3 | 6.2 / **5.2** | 8.2 / **7.6** |
