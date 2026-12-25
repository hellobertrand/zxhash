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
end(i)         = fold((s0 + L) ^ K[i], s1 ^ (K[i + 1] + seed))
piece(i, u, v) : absorb(u ^ (K[2i] + seed), v ^ (K[2i + 1] + seed)), but with lo + a for lo ^ a
```

`L` is `len` up to 192 bytes, `len * G` above. `s0` and `s1` start at 0. The results are:

```text
zxh64  = end(50)
zxh32  = low 32 bits of zxh64 ^ (zxh64 >> 32)
zxh128 = lo: end(50), hi: end(48)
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

[`tests/unit/test.c`](../tests/unit/test.c) holds a plain, unoptimised implementation
(`ref128`), against which every backend is compared.

## Stability

The results of `zxh64`, `zxh32` and `zxh128` may change before version 1.0: do not store them long
term yet. Every such change will be announced in the release notes. Within a version, they are the
same on every machine and backend.

`make test` checks this version with two values, which chain a function over lengths 0 to 1100:
`0x69C3556A043BDFF2` for `zxh64` and `0x34B492CA4CDEED25` for `zxh128`.

## Reference values

Input byte `i` is `i mod 256`, seed 0. The low half of `zxh128` is `zxh64`.

| len | zxh32 | zxh64 | zxh128, high half |
|---:|---|---|---|
| 0 | `0xBDDB0BE4` | `0x97807AAF2A5B714B` | `0xAF9BA525D7254A17` |
| 3 | `0xE7F7BD9D` | `0xF73236A010C58B3D` | `0x1CC5CF96FF490AC6` |
| 16 | `0x257B94CF` | `0x7853CBD75D285F18` | `0xA2AF2FAAB0B724A3` |
| 192 | `0x47BC1728` | `0x31A8274076143068` | `0x1C149CA7E4617105` |
| 193 | `0x2F1946F2` | `0x3C43D6E2135A9010` | `0x88F1CC60E16F7014` |
| 384 | `0x8F9BF2FD` | `0xD1E21A955E79E868` | `0x636CF046DB057033` |
| 640 | `0x44498F6C` | `0x52A24F1216EBC07E` | `0x4B45144DA0761248` |
| 641 | `0xB4F13D4C` | `0xF9B221D24D431C9E` | `0x37281C72A89CBFE5` |
| 4096 | `0xE629B19A` | `0x437ED128A55760B2` | `0x86190A3B90172965` |
