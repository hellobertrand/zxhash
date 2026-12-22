# Benchmarks

Measured with `make bench`: one core, one hash after the other, each hash seeding the next.
The "L2" rows walk through 2 MiB of data, the "DRAM" rows through 512 MiB. Run it on an idle
machine. It needs `rapidhash.h`, `lanehash.c` and `xxhash.h`
([where it looks for them](../cmake/zxhBench.cmake)).

These figures predate version 0.1.0, whose main loop is the same. They were built without
`-march=native` on Arm; `make bench` now passes it wherever the compiler accepts it.

## Long inputs

Apple M3, clang, one core, 2 MiB working set, median GB/s (`make bench`):

| block | rapidhash | lanehash | XXH3-64 | XXH64 | zxh |
|---|---:|---:|---:|---:|---:|
| 4 KiB | 50.8 | 53.4 | 41.1 | 15.8 | 79.0 |
| 64 KiB | 57.4 | 69.2 | 44.6 | 16.5 | 106.9 |
| 512 KiB | 57.7 | 71.4 | 44.9 | 16.7 | 106.5 |
| 2 MiB | 55.3 | 68.3 | 42.8 | 16.1 | 102.3 |

xxHash is 0.8.4 here and 0.8.3 on the cloud VMs. XXH3 is
timed without a seed, its fastest form.

ZXC decompression on the same machine, level 3, one thread, 512 KiB blocks, median MB/s,
measured with an earlier version of the same main loop:

| file | no checksum | rapidhash | lanehash | zxh |
|---|---:|---:|---:|---:|
| silesia.tar | 11322 | 9501 | 9785 | 10220 (+7.6 % over rapidhash) |
| enwik9 | 9835 | 8493 | 8737 | 9058 (+6.6 % over rapidhash) |

Arm Neoverse V2 cloud VM, this version, gcc without `-mcpu`, 2 MiB working set, median GB/s:

| block | rapidhash | lanehash | XXH3-64 | XXH64 | zxh |
|---|---:|---:|---:|---:|---:|
| 4 KiB | 28.4 | 27.7 | 28.6 | 14.8 | 38.9 |
| 64 KiB | 30.2 | 37.6 | 30.6 | 15.2 | 48.8 |
| 512 KiB | 31.2 | 40.0 | 31.3 | 15.1 | 49.4 |
| 2 MiB, data in DRAM | 22.4 | 23.2 | 22.3 | 13.3 | 24.4 |

Built with `-mcpu=native`, zxh also prefetches in software there: in a separate test that took
2 MiB blocks in DRAM from about 21 to 25 GB/s (rapidhash 20, lanehash 21), and 512 KiB blocks
in cache from about 48 to 51. Default builds do not, because the same prefetch makes Apple
CPUs up to three times slower on data in DRAM; `-DZXH_PREFETCH=6144` forces it.

AMD EPYC 9B45 (Zen 5) cloud VM, this version, AVX-512, median GB/s:

| block, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh |
|---|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 25.5 | 22.3 | 29.8 | 15.9 | 24.5 |
| 32 KiB, L1 | 40.3 | 174.7 | 134.2 | 22.8 | 119.8 |
| 4 KiB, L2 | 37.6 | 88.8 | 70.8 | 21.7 | 81.9 |
| 64 KiB, L2 | 40.3 | 113.5 | 93.1 | 22.8 | 119.2 |
| 512 KiB, L2 | 40.6 | 125.3 | 96.2 | 22.9 | 123.8 |
| 2 MiB, DRAM | 36.7 | 46.7 | 43.1 | 22.9 | 46.5 |

The "L2" rows walk through 2 MiB, more than the 1 MiB L2 of this CPU. The software prefetch
used with AVX-512 matters here: without it, an earlier version reached 102 GB/s at 512 KiB and 33 in DRAM.
lanehash varied between 119 and 129 GB/s at 512 KiB from run to run.

AMD EPYC 7B13 (Zen 3) cloud VM, this version, AVX2, median GB/s:

| block, data | rapidhash | lanehash | XXH3-64 | XXH64 | zxh |
|---|---:|---:|---:|---:|---:|
| 512 bytes, L1 | 18.6 | 17.8 | 23.2 | 8.7 | 16.4 |
| 32 KiB, L1 | 24.1 | 83.1 | 55.1 | 10.1 | 70.3 |
| 4 KiB, L2 | 23.2 | 50.4 | 47.1 | 9.9 | 51.9 |
| 64 KiB, L2 | 24.0 | 66.4 | 53.8 | 10.1 | 60.0 |
| 512 KiB, L2 | 24.1 | 69.4 | 54.5 | 10.1 | 67.4 |
| 2 MiB, DRAM | 20.3 | 25.8 | 24.9 | 9.9 | 24.8 |

## Where it does not win

- **Inputs of about 200 bytes to 1 KiB**: often slower than rapidhash or XXH3. At 512 bytes, one
  hash after the other, zxh takes 9 to 41 % more time than XXH3 depending on the CPU.
- **Independent short keys**: level with XXH3 or slower, see the next table.
- **AVX2 on Zen 3**: up to 11 % behind lanehash in L2 and 15 % in L1. XXH3 is ahead from 256
  bytes to 2 KiB, by up to 29 % at 512 bytes, and level in DRAM.
- **AVX-512 on Zen 5, data in L1**: 15 to 31 % behind lanehash from 1 KiB, and up to 18 % behind
  XXH3 (512 bytes), about 10 % from 8 KiB. In L2, 7 to 8 % behind lanehash at 4 and 8 KiB.
- **Scalar builds** (no SIMD, for example kernel code): 26 GB/s, less than half of rapidhash.
- **Data in DRAM on the other machines**: memory is the limit, within 5 % of lanehash
  from 32 KiB.
- Not measured: Intel CPUs.

## Short keys

Apple M3, median ns per hash, lower is better. "Chained" feeds each hash into
the next seed, which costs XXH3 a lot above 240 bytes; "independent" does not wait:

| length | chained: XXH3-64 | rapidhash | zxh | independent: XXH3-64 | rapidhash | zxh |
|---:|---:|---:|---:|---:|---:|---:|
| 8 | 7.2 | 4.7 | 4.2 | 1.4 | 1.4 | 1.4 |
| 32 | 4.8 | 5.6 | 4.8 | 1.9 | 1.9 | 2.1 |
| 128 | 6.7 | 8.2 | 7.7 | 5.6 | 4.2 | 4.6 |
| 256 | 19.0 | 11.4 | 12.1 | 10.9 | 6.8 | 10.2 |
| random 1 to 64 | 4.6 | 6.6 | 5.0 | 2.7 | 3.2 | 2.8 |
