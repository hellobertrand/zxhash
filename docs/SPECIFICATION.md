# zxhash Specification

All words are 64-bit and little-endian; arithmetic is modulo 2^64. `^` is XOR.

## Constants

- `K[0..51]`: the first 52 outputs of splitmix64 from state 0, listed as `zxh_k` in
  [`zxhash.h`](../src/lib/zxhash.h).
- `G = 0x9E3779B97F4A7C15`, that is 2^64 / golden ratio.

## Notation

```text
mul(a, b)      = (lo, hi), the halves of the 128-bit product a * b
fold(a, b)     = lo ^ hi of mul(a, b)
turn(a, m)     = lo + hi of mul(a, m), plus 1 if this sum exceeds 2^64 - 1
absorb(a, b)   : (lo, hi) = mul(a, b);  s0 ^= lo ^ a;  s1 += hi ^ b
end(i, t)      = fold((s0 + (len + t) * G) ^ K[i], s1 ^ (K[i + 1] + seed))
piece(i, u, v) : sum += u + v;  absorb(u ^ (K[2i] + seed), v ^ (K[2i + 1] + seed))
```

`s0`, `s1` and `sum` start at 0. From 9 bytes, the results are:

```text
zxh64  = end(50, 0)
zxh128 = lo: end(50, 0), hi: end(48, sum)
```

For every length, `zxh32` is the low 32 bits of `zxh64 ^ (zxh64 >> 32)`.

## len <= 8

The input makes one word `w`:

| len | w |
|---|---|
| 0 | 0 |
| 1 to 3 | `p[0] + 256 * p[len / 2] + 65536 * p[len - 1]` |
| 4 to 8 | first 4 bytes + 2^32 * last 4 bytes |

```text
x = w ^ seed
x = (x ^ (x >> 33)) * K[13]
x = x ^ (x >> 26) ^ (K[1] + len * G + seed * K[6])

zxh64  = turn(x, K[14])
zxh128 = lo: turn(x, K[14]), hi: turn(x ^ K[2], K[15])
```

Each step can be undone. `turn(a, m)` is `a * m` modulo 2^64 - 1, with 0 and 2^64 - 1 left as they
are, and `K[14]` and `K[15]` have no common factor with 2^64 - 1. So, for a given seed:

- two different inputs of the same length never have the same `zxh64`, nor the same high half;
- with 8 bytes, `zxh64` is a permutation of the 64-bit words, and so is the high half.

## 8 < len <= 192

| len | Pieces |
|---|---|
| 9 to 16 | `piece(0, first 8 bytes, last 8 bytes)` |
| 17 to 128 | With `m = ceil(len / 32)`: pieces 0, 2, .. 2(m - 1), piece `2q` at offset `16q`; pieces 3, 5, .. 2m - 1, piece `2q + 1` at `len - 16(q + 1)`; piece 23 at `len - 16` |
| 129 to 192 | Pieces 0, 1, 2.. at offset `16i` while `16i + 16 < len`; piece 23 at `len - 16` |

A piece at an offset takes the two words found there. The order of the pieces does not matter.

## 192 < len <= 640

Four pairs `(x[i], y[i]) = (K[2i] + seed, K[2i + 1] + seed)` go through blocks of 64 bytes: those at
offsets 0, 64, 128.. that start before `len - 64`, then the last 64 bytes, which may overlap the
previous block. With `u`, `v` the words at `16i` and `16i + 8` of the block:

```text
for i = 0..3:
  a = u ^ x[i],  b = v ^ y[i]
  (x[i], y[i]) = mul(a, b)
  first block only:  x[i] ^= a,  y[i] += b

then, for i = 0..3:  absorb(x[i] ^ K[2i + 8], y[i] ^ K[2i + 9])
```

The words of each block are added to `sum`, those of the last block twice.

## len > 640

The state is 48 lanes, `a[i] = K[i] + seed`. The input is read in strides of 384 bytes: every
full stride that ends before the end of the input, then its last 384 bytes, which may overlap the
previous stride, go through `step`. The length is only used at the end, so the
[streaming functions](API.md#streaming) return the same results:

```text
x[i] = a[i] ^ word i of the stride           for i = 0..47
X(q) = x[16q .. 16q + 7],  Y(q) = x[16q + 8 .. 16q + 15],  n = (q + 1) mod 3

for q = 0..2, k = 0..7:                      lo32, hi32: halves of a lane
  a[16q + k]     = Y(n)[k] + hi32(X(q)[k]) * hi32(Y(q)[k])
  a[16q + k + 8] = X(n)[k] + lo32(X(q)[k]) * lo32(Y(q)[k])
```

The 48 lanes then become 16. With `X(q)`, `Y(q)` now taken from `a`, sums over `q = 0..2`:

```text
for k = 0, 2, 4, 6:
  j[k]     = sum of Y(q)[k]     + lo32(X(q)[k + 1]) * lo32(Y(n)[k + 1])
  j[k + 1] = sum of Y(q)[k + 1] + hi32(X(q)[k + 1]) * hi32(Y(n)[k + 1])
  j[k + 8] = sum of X(q)[k]     + lo32(X(q)[k])     * lo32(Y(n)[k])
  j[k + 9] = sum of X(q)[k + 1] + hi32(X(q)[k])     * hi32(Y(n)[k])

for i = 0, 2, .. 14:  absorb(j[i] ^ K[i + 1], j[i + 1] ^ K[i])
```

`sum` stays 0 here.

[`tests/unit/test.c`](../tests/unit/test.c) holds a plain, unoptimised implementation
(`ref128`), against which every backend is compared.

## Stability

The results of `zxh32`, `zxh64` and `zxh128` may change before version 1.0: do not store them long
term yet. Every such change will be announced in the release notes. Within a version, they are the
same on every machine and backend.

`make test` checks this version with two values, which chain a function over lengths 0 to 1100: each
result is the next seed. Input byte `i` is `(167 * i + 13) mod 256`.

```text
c = 0;  for len = 0..1100:  c = zxh64(input, len, c)                 gives 0x8AF948593E44E542
c = 0;  for len = 0..1100:  c = lo ^ hi of zxh128(input, len, c)     gives 0x445F4339F4D00698
```

## Reference values

Input byte `i` is `i mod 256`, and `G` is the [constant](#constants) `0x9E3779B97F4A7C15`. The low
half of `zxh128` is `zxh64`.

| len | seed | zxh32 | zxh64 | zxh128, high half |
|---:|:---:|---|---|---|
| 0 | 0 | `0xF5EBCB65` | `0xF3E371080608BA6D` | `0x8F749651AA33915C` |
| 3 | 0 | `0x9B6603FB` | `0xC54E2EFC5E282D07` | `0xF0D9F94A0C505A80` |
| 8 | 0 | `0x994011FF` | `0x620C370DFB4C26F2` | `0x2934969A94A348A5` |
| 16 | 0 | `0x50ED19EC` | `0x8EB2C37FDE5FDA93` | `0x2AF5085C5EDF5B61` |
| 192 | 0 | `0xB41B8564` | `0x60FBAB9CD4E02EF8` | `0x4548B734BEE16D40` |
| 193 | 0 | `0x2F1946F2` | `0x3C43D6E2135A9010` | `0xDB28F5AD4C8B3192` |
| 384 | 0 | `0x8F9BF2FD` | `0xD1E21A955E79E868` | `0xDBA678C83DC7BC6C` |
| 640 | 0 | `0x44498F6C` | `0x52A24F1216EBC07E` | `0x8B6E2E920D1BBE92` |
| 641 | 0 | `0xBAEE516A` | `0xFFEA85384504D452` | `0xCD2C3F3B985D50A6` |
| 4096 | 0 | `0xD9E02134` | `0xC56D4B741C8D6A40` | `0xCB50A3A1F45ED12A` |
| 2 | `G` | `0x21B52CDB` | `0x7E04B6835FB19A58` | `0x1CB16A7D9A2BB335` |
| 4 | `G` | `0x1AC54F46` | `0x622CBC4E78E9F308` | `0x4C9E8D35731F4F94` |
| 8 | `G` | `0x06145C7D` | `0x90C530C296D16CBF` | `0x0442E287B976AA1D` |
| 33 | `G` | `0xC7E9BBBC` | `0xB2C40F67752DB4DB` | `0x61AD3593792EDA0B` |
| 128 | `G` | `0xAD3FB8AE` | `0xFF560B185269B3B6` | `0x0E2B3F4460645280` |
| 256 | `G` | `0x0626AC67` | `0xB807B61FBE211A78` | `0x14FDEF2B7EE3B018` |
| 768 | `G` | `0x3489737D` | `0xB7BD0EE383347D9E` | `0xBB053962E8485F43` |
