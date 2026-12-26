# Benchmarks

Median GB/s from `make bench`, version 0.1.0: one core, `-march=native`, each hash seeding the next.
Compiled with clang 21 on Apple M3, GCC 14.2 on SpacemiT X60 and Loongson 3C5000L, and
GCC 14.4 on the other machines.

The data is already in the CPU cache, except in the rows "from memory".

lanehash is v0.5.1, which has no NEON code. xxHash is 0.8.4; XXH3 is timed without a seed, its fastest form.

## Long inputs

In bold, the fastest hash of each row.

![Throughput of the 64-bit hashes on chunks of 512 bytes, 4 KiB and 512 KiB, on six CPUs](images/bench-sizes.svg)

![Throughput of the 128-bit hashes on chunks of 512 bytes, 4 KiB and 512 KiB, on six CPUs](images/bench-sizes-128.svg)

### Apple M3 (NEON)

64-bit hashes, GB/s, higher is better:

| chunk | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes | **33.1** | 28.5 | 11.1 | 24.8 | 12.7 |
| 4 KiB | **78.8** | 50.8 | 25.6 | 41.2 | 16.0 |
| 512 KiB | **108.6** | 57.8 | 29.8 | 44.8 | 16.7 |
| 2 MiB, from memory | **57.5** | 52.7 | 29.3 | 42.3 | 16.5 |

128-bit hashes, GB/s, higher is better:

| chunk | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes | **33.4** | 10.5 | 23.1 |
| 4 KiB | **79.0** | 25.2 | 40.7 |
| 512 KiB | **108.9** | 29.8 | 44.9 |
| 2 MiB, from memory | **59.2** | 29.3 | 42.9 |

### Neoverse V2 (NEON)

64-bit hashes, GB/s, higher is better:

| chunk | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes | **21.9** | 19.9 | 8.3 | 19.4 | 12.9 |
| 4 KiB | **37.2** | 28.3 | 19.3 | 25.6 | 15.1 |
| 512 KiB | **49.7** | 30.8 | 23.5 | 28.0 | 15.4 |
| 2 MiB, from memory | **23.1** | 21.2 | 19.4 | 20.6 | 13.3 |

128-bit hashes, GB/s, higher is better:

| chunk | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes | **20.1** | 7.7 | 17.6 |
| 4 KiB | **37.1** | 18.9 | 25.2 |
| 512 KiB | **47.8** | 23.6 | 27.9 |
| 2 MiB, from memory | **23.1** | 19.5 | 20.6 |

### EPYC 9B45 (Zen 5, AVX-512)

64-bit hashes, GB/s, higher is better:

| chunk | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes | **30.2** | 25.7 | 22.4 | 29.7 | 16.1 |
| 4 KiB | 83.1 | 38.0 | **94.1** | 73.9 | 21.7 |
| 512 KiB | 123.9 | 40.7 | **127.5** | 98.7 | 23.0 |
| 2 MiB, from memory | 46.3 | 36.1 | **46.4** | 43.3 | 22.7 |

128-bit hashes, GB/s, higher is better:

| chunk | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes | 26.1 | 18.3 | **28.7** |
| 4 KiB | **82.7** | 73.3 | 72.9 |
| 512 KiB | 123.3 | **127.6** | 98.9 |
| 2 MiB, from memory | 45.5 | **45.6** | 43.1 |

### EPYC 7B13 (Zen 3, AVX2)

64-bit hashes, GB/s, higher is better:

| chunk | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| 512 bytes | 19.7 | 18.6 | 17.9 | **22.7** | 8.6 |
| 4 KiB | **52.8** | 23.2 | 50.6 | 47.1 | 9.8 |
| 512 KiB | **68.8** | 24.0 | 68.6 | 55.1 | 10.1 |
| 2 MiB, from memory | 25.4 | 20.7 | **26.4** | 25.4 | 9.9 |

128-bit hashes, GB/s, higher is better:

| chunk | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes | 17.7 | 13.8 | **19.0** |
| 4 KiB | **48.8** | 46.4 | 45.6 |
| 512 KiB | **65.5** | 63.9 | 54.5 |
| 2 MiB, from memory | 25.4 | **26.5** | 25.6 |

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
| 512 bytes | 9.5 | **9.7** | 6.3 | 9.2 | 5.7 |
| 4 KiB | **18.2** | 12.3 | 11.5 | 14.6 | 8.2 |
| 512 KiB | **25.1** | 13.1 | 12.8 | 16.2 | 8.8 |
| 2 MiB, from memory | 7.4 | 9.1 | 9.7 | **10.3** | 7.2 |

128-bit hashes, GB/s, higher is better:

| chunk | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| 512 bytes | 7.4 | 5.3 | **7.8** |
| 4 KiB | **18.7** | 11.0 | 14.1 |
| 512 KiB | **25.1** | 12.8 | 16.5 |
| 2 MiB, from memory | 7.5 | 9.7 | **10.3** |

lanehash changes speed from one launch to the next, 8 or 13 GB/s at 512 KiB: this is a
fast launch. Without `-mlasx`, zxhash uses LSX: 15 GB/s there.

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
| 64 bytes | **16.3** / 13.4 | 9.3 / **11.0** | **24.4** / 18.7 | **11.4** / 9.2 | **0.9** / 0.6 | **2.4** / 2.0 |
| 256 bytes | **22.4** / 21.7 | **16.1** / 15.1 | **31.2** / 23.9 | **19.6** / 18.7 | **1.3** / 0.8 | 3.4 / **3.9** |
| 1 KiB | **34.4** / 33.4 | **23.7** / 22.2 | 41.2 / **52.3** | 27.3 / **34.2** | **1.2** / 1.1 | 4.9 / **8.6** |
| 4 KiB | **70.2** / 40.9 | **39.1** / 27.0 | **96.0** / 76.0 | **49.0** / 45.3 | **2.2** / 1.3 | 12.8 / **13.8** |
| 16 KiB | **94.8** / 43.5 | **47.1** / 28.7 | **115.6** / 85.8 | **60.3** / 49.4 | **2.5** / 1.4 | **20.3** / 15.9 |
| 64 KiB | **104.9** / 44.2 | **49.7** / 28.9 | **122.8** / 89.2 | **62.8** / 51.5 | **2.3** / 1.4 | **23.4** / 16.6 |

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
