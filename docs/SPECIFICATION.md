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

The state is 8 lanes, `a[i] = K[36 + i]`, and `c[i] = 0`, which only `zxh128` needs. The input is
read in blocks of 128 bytes: those at offsets 0, 128, 256.. that start before `len - 128`, then the
last 128 bytes, which may overlap the previous block. With `u[0..7]` and `w[0..7]` the two halves of
a block, and `t` its number, or 35 for the last one:

```text
x[i] = u[i] ^ K[t + i],  y[i] = (w[i] ^ K[t + 8 + i]) + seed     for i = 0..7

for i = 0..7, with n = i ^ 1:                lo32, hi32: halves of a word
  a[i] = (a[i] ^ (a[i] << 7)) + u[n] + (w[i] with its halves swapped)
         + lo32(x[i]) * lo32(y[i]) + hi32(x[n]) * hi32(y[n])
  c[i] = 2 * c[i] + hi32(a[i])

then:  sum = sum of a[i] + c[i] over i = 0..7
       for i = 0, 2, 4, 6:  absorb(a[i] ^ K[i + 17], a[i + 1] ^ K[i + 16])
```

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

`make test` checks this version with two values, which chain a function over lengths 0 to 1100:
`0x5AD6E34D06C4A51C` for `zxh64` and `0xAED349DA8A0A1D60` for `zxh128`.

## Reference values

Input byte `i` is `i mod 256`, seed 0. The low half of `zxh128` is `zxh64`.

| len | zxh32 | zxh64 | zxh128, high half |
|---:|---|---|---|
| 0 | `0x7E4C7C10` | `0xDB58C89DA514B48D` | `0x8D2C5EC385471948` |
| 3 | `0x5284C576` | `0x8AEC2D1CD868E86A` | `0x59EECC22BC76AB31` |
| 16 | `0x50ED19EC` | `0x8EB2C37FDE5FDA93` | `0x2AF5085C5EDF5B61` |
| 192 | `0xB41B8564` | `0x60FBAB9CD4E02EF8` | `0x4548B734BEE16D40` |
| 193 | `0x73DF8633` | `0xBB9E2281C841A4B2` | `0xA17B5DCFD44F073F` |
| 384 | `0x8B231490` | `0xC58C33944EAF2704` | `0x00D44676EFD51216` |
| 640 | `0x8B593FB2` | `0xC4B629384FEF168A` | `0xB48AB3073DB9E459` |
| 641 | `0xB4F13D4C` | `0xF9B221D24D431C9E` | `0x37281C72A89CBFE5` |
| 4096 | `0xE629B19A` | `0x437ED128A55760B2` | `0x86190A3B90172965` |
