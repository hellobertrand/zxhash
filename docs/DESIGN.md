# zxhash Design

This note explains why zxhash is built the way it is, what can be shown about it, what was measured,
and what it does not claim. It covers version 0.1.0 as defined in [SPECIFICATION.md](SPECIFICATION.md),
whose notation it uses. Every number comes from [`tests/design/checks.c`](../tests/design/checks.c)
unless another source is named; the results are the same on every backend.

## Goals

- Detect accidental corruption of data at rest or in transit, with a collision probability close to
  that of a random function: about 2^-64 for `zxh64`, 2^-32 for `zxh32`.
- Be as fast as possible from 4 KiB, on every CPU with 128-bit SIMD, with the same result everywhere.
- Stay a single C99 header with a short specification.

Not goals: resisting someone who chooses the data, keeping the seed secret, short keys in hash
tables.

## Overview

| Input | Path | Core operation |
|---|---|---|
| 0 to 192 bytes | short | 16-byte pieces, each under its own key, absorbed into a 128-bit pair `s` |
| 193 to 640 bytes | mid | four chains of 64x64->128 products over 64-byte blocks |
| more than 640 bytes | long | 48 64-bit lanes updated with 32x32->64 products, 384 bytes per stride |

All paths end the same way: the length enters `s0`, then one or two 64x64->128 products fold `s`
into the result. The long path carries the speed and most of this note.

## The long path

### Why 32x32 products

Every SIMD instruction set that zxhash targets has a 32x32->64 multiply over vector lanes:
`pmuludq` (SSE2, AVX2, AVX-512), `umlal` (NEON), `vwmaccu` (RVV), `xvmulwev` (LASX),
`extmul` (wasm). SSE2, AVX2, AVX-512, NEON and wasm have no 64x64->128 one, and since the result
must be the same everywhere, they set the design. A 32x32 product is the strongest mixing that runs
at full vector width on all of them. XXH3 makes the same choice.

A 32x32 product has two known flaws, and the step is arranged around both.

1. **A zero factor erases the other.** If `lo32(X)` is 0, `lo32(Y)` does not reach the product.
   So every word is also added, unchanged, to a lane: the words of pair `n` are added to the
   products of pair `q` (the `Y(n)` and `X(n)` terms of the step). No input bit can be lost in a
   step.
2. **Carries only move up.** Bit `j` of a product depends only on bits `0..j` of its factors. The
   step multiplies each 32-bit half separately and puts the 64-bit product in a full lane: the
   high halves `hi32 x hi32` land in the low half of a lane, and the low halves `lo32 x lo32`
   reach its high half. Both halves feed each other within one step.

The products are added to the rows of the next pair rather than to their own row. Per the comment
in `zxhash.h`, with its own row, constant data would drive low halves to zero, where two flipped bits
can cancel.

### Four independent groups

The step mixes the two lanes of each 128-bit piece, and the three pairs among themselves, but never
lanes at different positions. The 48 lanes form four groups of 12 lanes that do not interact until
the reduction. With `k = 0, 2, 4, 6`, group `k / 2` holds lanes `16q + k`, `16q + k + 1`,
`16q + k + 8` and `16q + k + 9`, for `q = 0..2`:

| Group | Lanes |
|---|---|
| 0 | 0, 1, 8, 9, 16, 17, 24, 25, 32, 33, 40, 41 |
| 1 | 2, 3, 10, 11, 18, 19, 26, 27, 34, 35, 42, 43 |
| 2 | 4, 5, 12, 13, 20, 21, 28, 29, 36, 37, 44, 45 |
| 3 | 6, 7, 14, 15, 22, 23, 30, 31, 38, 39, 46, 47 |

The join keeps this: group `k / 2` gives `j[k]`, `j[k + 1]`, `j[k + 8]` and `j[k + 9]`. The
reduction then absorbs `(j[0], j[1])`, `(j[2], j[3])`, and so on: each group reaches `s` through two
64x64 products, and only there do the groups meet.

So the long path is four parallel hashes with a 768-bit state each. That is far more than the
128 bits that reach `s`. In 200,000 trials, a flipped bit never reached a lane outside its group
(see [Diffusion](#diffusion)).

### A difference never vanishes in one stride, unless all three pairs differ

Take two states that differ, and the same stride of data. After the XOR with the data, the words
`x` differ exactly as the states do. Row `q` of the new state is the words of pair `n = q + 1`,
passed through, plus the products of pair `q`:

```text
new row q = pass(pair q + 1) + products(pair q)
```

If pair `q` is the same in both states, its products are the same, so the new rows can only be equal
if pair `q + 1` is the same too. Going around the cycle of three pairs: if one pair of a group is
the same in both states, all three are, and the states did not differ in that group. **A difference
that touches only one or two pairs of a group always survives the stride.** A single flipped bit is
such a difference.

To vanish, a difference must touch all three pairs, and in each of them the product difference of
the previous pair must cancel the passed-through difference exactly, lane by lane. If only one factor
of a product changes, by `d`, the product changes by `d` times the other factor, a 32-bit value: it
hits a given value for at most one value of that factor, so about 2^-32 for a random state. With at
least one such lane in each pair, a difference vanishes in one stride with probability around 2^-96
at most. This is a heuristic, not a proof: it assumes that the state is uniform and that the lanes
behave independently.

### Diffusion

One bit of the state flipped (the same as one bit of the data in the next stride), then identical
data, 200,000 trials. A group has 12 lanes, 768 bits:

| Strides after the flip | Lanes that differ, mean (min) | Bits that differ, mean |
|---:|---:|---:|
| 1 | 2.00 (2) | 18.9 |
| 2 | 4.95 (4) | 83.7 |
| 3 | 9.83 (6) | 237.2 |
| 4 | 11.98 (10) | 350.1 |
| 5 | 12.00 (12) | 381.0 |
| 8 | 12.00 (12) | 383.9 |
| 16 | 12.00 (12) | 384.0 |

After five strides, 1,920 bytes, half of the 768 bits differ, as for two unrelated states. No
difference vanished in the 3.2 million strides measured.

A change in the last strides, where the difference is still sparse, goes through the join and the
64x64 products of the reduction, and is still well mixed: every one of the 4,194,304 single-bit flips of a 512 KiB input changes `zxh64` in 32.0 bits on
average, 13 at least.

### Long inputs: the state does not shrink in practice

The step is not built as a permutation of the state: two states may lead to the same one. At worst,
it behaves like a random function. After `t` applications of random functions on a set of `N`
values, about `2N / t` values remain reachable (Flajolet and Odlyzko, *Random Mapping Statistics*,
EUROCRYPT '89). A group has `N = 2^768`. After 2^30 strides, 384 GiB, a group keeps about 2^739
possible values, still far beyond the 128 bits of `s`.

### Constant inputs

Zeros, `0xFF`, and one random stride repeated, under 4,096 seeds. For each of the 3,072 bits of the
state, the share of seeds where it is 1. With 4,096 random states, the largest deviation from 0.5 is
about 0.03:

| Strides | zeros | 0xFF | one stride repeated |
|---:|---:|---:|---:|
| 1 | 0.5000 | 0.5000 | 0.5000 |
| 16 | 0.0322 | 0.0281 | 0.0264 |
| 256 | 0.0283 | 0.0291 | 0.0276 |
| 4,096 | 0.0295 | 0.0315 | 0.0283 |
| 65,536 | 0.0332 | 0.0308 | 0.0254 |

No 32-bit half of a lane was ever 0. The bias at one stride comes from the seed, not the data: see
[The seed](#the-seed).

### Length, last stride, streaming

The long path reads every full stride that ends before the end, then the last 384 bytes, which may
overlap the previous stride. No padding, no buffer, and every byte is read. The length enters only at
the end, added to `s0` after a multiplication by `G`. This is what makes the streaming functions give
the same results as the one-shot ones.

## The short and mid paths

**Short, up to 192 bytes.** Every byte is read: two overlapping words from 1 to 16 bytes (three
bytes below 4), then 16-byte pieces from both ends up to 128, then from the start up to 192, each with the last 16 bytes. Each
piece has its own pair of keys, so moving data to another place changes the result. A piece is
absorbed with `s0 ^= lo + a` and `s1 += hi ^ b`: the words `a` and `b` are put back into their
product, so a factor of 0 or 1 cannot erase the other. The pieces do not depend on `s`, so their order
does not matter: `s` is a sum of independent terms, as in the same range of XXH3.

**Mid, 193 to 640 bytes.** Four chains each carry a pair `(x, y)` through 64-byte blocks:
`a = u ^ x`, `b = v ^ y`, then `(x, y) = mul(a, b)` and `x += a`, `y ^= b`. Four chains hide the
latency of the multiplier. Without the last two operations, a word `u` equal to the current `x` would
make the product 0 and erase `v` and everything the chain read before; with them, the pair keeps
`b`, which holds `y`, and `x` is the known `u`.

**Why `+ a` and not `^ a`.** With `b = 1` the product is `(a, 0)`: `lo ^ a` is 0 whatever `a` is, so
the factor 1 would erase `a` as 0 did. `lo + a` is `2a`, which loses only the top bit of `a`. On the
other side, `a = 1` gives `(b, 0)` and `hi ^ b` keeps `b`. `checks mid` and the unit test `factors`
plant these factors: the inputs all give different results. The reduction of the long path still uses
`lo ^ a`; there the factors come from the whole state, not directly from the data.

On an Apple M3, against a mid path that puts nothing back after the first block, 256 bytes take
about 5 % more time in throughput and 640 bytes about 15 %, with a latency from 0 to 13 % higher;
`x ^= a` cost more, up to 27 %. The cost on x86 was only measured with `x ^= a`: on a Xeon with
AVX-512 (Cascade Lake), 5 to 10 % from 193 to 320 bytes and 20 to 35 % from 512 to 640.

## The seed

The seed is added to every key and lane. In the long path, all lanes start at `K[i] + seed`, so the
differences between lanes do not depend on the seed. The low bits of the first strides are then
correlated with the seed: with zero data, one stride leaves some bits of the state fixed across all
seeds, and some bias remains for the next few strides; it is gone at 16 (see
[Constant inputs](#constant-inputs)).

This does not reach the result. All-zero inputs of 0 to 4,096 bytes under 2^20 seeds, sequential or
random: the largest bias of the 128 output bits of `zxh128` stays between 0.0011 and 0.0016, as for a
random function (about 0.0014). SMHasher3 seed tests pass.

The seed separates domains of use. It is not a secret: zxhash makes no claim of resistance to
flooding attacks, even with a random seed.

## Error detection

A hash guarantees nothing deterministic. A CRC of degree `n` detects every burst of up to `n` bits,
and a few flipped bits up to a given block size, but it is linear: it misses every error pattern that
is a multiple of its polynomial, always. A hash has no such guarantee and no such blind spot: any
corruption should escape with probability about 2^-64 for `zxh64` and 2^-32 for `zxh32`, whatever its
shape.

What was measured, with random data:

| Errors | Cases | Same `zxh64` | Same `zxh32` | Expected same `zxh32` |
|---|---:|---:|---:|---:|
| Every single-bit flip, lengths 1 to 1,100 | 4,844,400 | 0 | 0 | 0.001 |
| Every single-bit flip, 4 KiB | 32,768 | 0 | 0 | 0.00001 |
| Every single-bit flip, 64 KiB | 524,288 | 0 | 0 | 0.0001 |
| Every single-bit flip, 512 KiB | 4,194,304 | 0 | 0 | 0.001 |
| Every burst of 2 to 64 bits at every position, 4 KiB | 2,062,368 | 0 | 0 | 0.0005 |
| Every swap of two 8-byte words, 4 KiB | 130,816 | 0 | 0 | 0.00003 |
| Random double flips, 4 KiB | 39,998,810 | 0 | 0 | 0.009 |
| 512 KiB: swapped strides and pages, zeroed and duplicated sectors, `0xFF` pages | 3,666 | 0 | 0 | 0.000001 |

For the single-bit flips, `zxh128.hi` never stayed the same either, and the output bits of `zxh64`
changed with probability 0.5 within statistical noise (largest deviation 0.0066 to 0.0092 at 4 KiB
over four sets of data, 0.0016 at 64 KiB).

These 52 million cases rule out, with 95 % confidence, a blind spot that would let more than one
such error in 2^24 through. They cannot tell 2^-32 from better, and say nothing beyond. That is what
SMHasher3 and the arguments above are for.

So at 32 bits, as in ZXC, no error pattern is known to escape more often than 1 in 2^32, and none is
guaranteed to be caught. With one corrupted block a day, an undetected one is expected about every
12 million years.

## Known weaknesses

**Collisions on purpose.** With a known seed, the data of a stride is XORed into the whole state, so
the next stride can cancel any change in the one before. [API.md](API.md#what-it-is-not-for) says so.
Without the seed, no attack is known, and none is excluded.

**Weak start under related seeds.** See [The seed](#the-seed): invisible in the results, but a reason
not to treat the seed as a key.

## Open questions

- A bound on differences that vanish over several strides, beyond the heuristic of one stride: for
  example, a search for differential trails on a narrower model of the step, with a SAT or MILP solver.
- Independent review, and SMHasher3 upstream.
- The cost of the mid path with `x += a` on x86, RISC-V, LoongArch and Arm cores other than the M3.

## Reproduce

```sh
cc -O3 -march=native -fopenmp -Isrc/lib tests/design/checks.c -o checks && ./checks
```

Under a minute on two cores. `./checks flips`, `errors`, `blocks`, `diffusion`, `constant`, `seeds`
or `mid` runs one group.
