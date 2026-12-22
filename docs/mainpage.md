# ZXH API Reference

ZXH is a fast, non-cryptographic checksum in one C99 header, `zxh.h`. It returns the same
value on every platform and SIMD backend.

- zxh64() - 64-bit checksum.
- zxh32() - the same, folded to 32 bits.
- zxh128() - 128-bit checksum, whose low half is zxh64().
- zxh_backend() - name of the SIMD backend compiled in.
- \ref version - version macros.

For benchmarks and installation see the
[README](https://github.com/hellobertrand/zxh#readme); for the algorithm see the
[specification](https://github.com/hellobertrand/zxh/blob/main/docs/SPECIFICATION.md).
