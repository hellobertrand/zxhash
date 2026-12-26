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
absorb(a, b)   : (lo, hi) = mul(a, b);  s0 ^= lo ^ a;  s1 += hi ^ b
end(i, t)      = fold((s0 + (len + t) * G) ^ K[i], s1 ^ (K[i + 1] + seed))
piece(i, u, v) : sum += u + v;  absorb(u ^ (K[2i] + seed), v ^ (K[2i + 1] + seed))
```

`s0`, `s1` and `sum` start at 0. The results are:

```text
zxh64  = end(50, 0)
zxh32  = low 32 bits of zxh64 ^ (zxh64 >> 32)
zxh128 = lo: end(50, 0), hi: end(48, sum)
```

## len <= 192

| len | Pieces |
|---|---|
| 0 | `piece(0, 0, 0)` |
| 1 to 3 | `piece(0, p[0] + 256 * p[len / 2] + 65536 * p[len - 1], 0)` |
| 4 to 7 | `piece(0, first 4 bytes, last 4 bytes)`, zero-extended |
| 8 to 16 | `piece(0, first 8 bytes, last 8 bytes)` |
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

for q = 0..2, k = 0, 2, 4, 6:                lo32, hi32: halves of a lane
  a[16q + k]     = Y(n)[k]     + lo32(X(q)[k + 1]) * lo32(Y(q)[k + 1])
  a[16q + k + 1] = Y(n)[k + 1] + hi32(X(q)[k + 1]) * hi32(Y(q)[k + 1])
  a[16q + k + 8] = X(n)[k]     + lo32(X(q)[k])     * lo32(Y(q)[k])
  a[16q + k + 9] = X(n)[k + 1] + hi32(X(q)[k])     * hi32(Y(q)[k])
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

The results of `zxh64`, `zxh32` and `zxh128` may change before version 1.0: do not store them long
term yet. Every such change will be announced in the release notes. Within a version, they are the
same on every machine and backend.

`make test` checks this version with two values, which chain a function over lengths 0 to 1100: each
result is the next seed. Input byte `i` is `(167 * i + 13) mod 256`.

```text
c = 0;  for len = 0..1100:  c = zxh64(input, len, c)                 gives 0x6F7DDDFF2D48FF4C
c = 0;  for len = 0..1100:  c = lo ^ hi of zxh128(input, len, c)     gives 0xE42B97FD2F0C8044
```

## Reference values

Input byte `i` is `i mod 256`, and `G` is the [constant](#constants) `0x9E3779B97F4A7C15`. The low
half of `zxh128` is `zxh64`.

| len | seed | zxh32 | zxh64 | zxh128, high half |
|---:|:---:|---|---|---|
| 0 | 0 | `0x7E4C7C10` | `0xDB58C89DA514B48D` | `0x8D2C5EC385471948` |
| 3 | 0 | `0x5284C576` | `0x8AEC2D1CD868E86A` | `0x59EECC22BC76AB31` |
| 16 | 0 | `0x50ED19EC` | `0x8EB2C37FDE5FDA93` | `0x2AF5085C5EDF5B61` |
| 192 | 0 | `0xB41B8564` | `0x60FBAB9CD4E02EF8` | `0x4548B734BEE16D40` |
| 193 | 0 | `0x2F1946F2` | `0x3C43D6E2135A9010` | `0xDB28F5AD4C8B3192` |
| 384 | 0 | `0x8F9BF2FD` | `0xD1E21A955E79E868` | `0xDBA678C83DC7BC6C` |
| 640 | 0 | `0x44498F6C` | `0x52A24F1216EBC07E` | `0x8B6E2E920D1BBE92` |
| 641 | 0 | `0xB4F13D4C` | `0xF9B221D24D431C9E` | `0x37281C72A89CBFE5` |
| 4096 | 0 | `0xE629B19A` | `0x437ED128A55760B2` | `0x86190A3B90172965` |
| 2 | `G` | `0x4A1E6989` | `0x4CBFB6BA06A1DF33` | `0xDD7D3DEC375B91FD` |
| 4 | `G` | `0xF034FF20` | `0x6ED5EED09EE111F0` | `0x41FEECFCDDD6BCF2` |
| 33 | `G` | `0xC7E9BBBC` | `0xB2C40F67752DB4DB` | `0x61AD3593792EDA0B` |
| 128 | `G` | `0xAD3FB8AE` | `0xFF560B185269B3B6` | `0x0E2B3F4460645280` |
| 256 | `G` | `0x0626AC67` | `0xB807B61FBE211A78` | `0x14FDEF2B7EE3B018` |
| 768 | `G` | `0xD7F419E2` | `0xA573687E7287719C` | `0xC1FBC5132ED771CC` |
