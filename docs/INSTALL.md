# Installing and Integrating zxhash

zxhash is one file. Copying `src/lib/zxhash.h` into your project is a supported way to use it.

## CMake

As a subdirectory or with FetchContent (tests and install rules are then off by default):

```cmake
add_subdirectory(third_party/zxhash)
target_link_libraries(app PRIVATE zxhash::zxhash)
```

As an installed package:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
sudo cmake --install build        # or --prefix <dir>
```

```cmake
find_package(zxhash REQUIRED)
target_link_libraries(app PRIVATE zxhash::zxhash)
```

The package comes with the `zxhsum` command. To install the header without building anything, or to
configure for iOS, add `-DZXH_BUILD_CLI=OFF` to the first `cmake` command.

## pkg-config

```bash
cc app.c $(pkg-config --cflags libzxhash)
```

## One binary for several CPUs

`zxhash.h` picks its backend when it is compiled: SSE2 on x86-64, NEON on 64-bit ARM and LSX on
LoongArch with a recent compiler, unless the compiler is told otherwise. To use AVX2, AVX-512, SVE2
or LASX on the CPUs that have them, link to the optional `zxhash::dispatch` instead, from a
subdirectory or FetchContent (it is not installed), and call the
[`_dispatch` functions](API.md#run-time-dispatch):

```cmake
add_subdirectory(third_party/zxhash)
target_link_libraries(app PRIVATE zxhash::dispatch)
```

Without CMake, compile the same file several times. On x86-64:

```bash
cc -O3 -DZXH_DISPATCH_X86 -c zxhash_dispatch.c -o dispatch.o
cc -O3 -DZXH_VARIANT=avx2 -mavx2 -c zxhash_dispatch.c -o avx2.o
cc -O3 -DZXH_VARIANT=avx512 -mavx512f -c zxhash_dispatch.c -o avx512.o
```

On 64-bit ARM with Linux or Android, with GCC 10, Clang 11 or later:

```bash
cc -O3 -DZXH_DISPATCH_ARM64 -c zxhash_dispatch.c -o dispatch.o
cc -O3 -DZXH_VARIANT=sve2 -march=armv8-a+sve2 -c zxhash_dispatch.c -o sve2.o
```

On 64-bit LoongArch with Linux, with GCC 14, Clang 18 or later:

```bash
cc -O3 -DZXH_DISPATCH_LOONGARCH -c zxhash_dispatch.c -o dispatch.o
cc -O3 -DZXH_VARIANT=lsx -mlsx -c zxhash_dispatch.c -o lsx.o
cc -O3 -DZXH_VARIANT=lasx -mlasx -c zxhash_dispatch.c -o lasx.o
```

For a shared library, add `-fPIC -fvisibility=hidden` to these commands; CMake does it already.
On other CPUs, compile the file once, without `-D` or `-m` options.

The dispatcher goes up from the flags of your build, never below them: for a binary meant for other
machines, do not build with `-march=native`, `-mavx2`, `-march=armv9-a` or `-mlasx`, with CMake or
without.

On Windows before 10 version 2004, and on Server 2019, the system does not report AVX2 and AVX-512:
SSE2 is used, with the same results. On ARM, macOS and Windows always get NEON.

## Release archives

The [Releases page](https://github.com/hellobertrand/zxhash/releases) has one archive per platform,
`zxhash-<version>-<platform>`, with `zxhsum`, the header and the CMake and pkg-config files:

| Platform | Archive | Needs |
|---|---|---|
| `linux-x86_64`, `linux-arm64` | `.tar.gz` | glibc 2.34 |
| `macos-x86_64`, `macos-arm64` | `.tar.gz` | macOS 11 |
| `windows-x86_64`, `windows-arm64` | `.zip` | no other runtime |

`zxhash-<version>.tar.gz` is the source, and `zxhash-<version>-sbom.spdx.json` the software bill of
materials, in SPDX 2.3: zxhash contains no third-party code. Before you extract an archive, check it:

```bash
minisign -Vm checksums.sha256 -P 'RWQV0cpiyJYPkxF5iIysJzKNtzcGphqeyyFkiFErLMo5UZkWisGBxkNB'
sha256sum -c checksums.sha256 --ignore-missing
gh attestation verify zxhash-<version>-<platform>.tar.gz --repo hellobertrand/zxhash # .zip on Windows
```

The `.intoto.jsonl` file is the SLSA provenance of the same files, for
[slsa-verifier](https://github.com/slsa-framework/slsa-verifier).

## Build options

They only concern `zxhsum`, the tests and the benchmark.

| Option | Default | Effect |
|---|---|---|
| `ZXH_NATIVE_ARCH` | ON | `-march=native` for the `native` test and the benchmark |
| `ZXH_BUILD_CLI` | ON | `zxhsum`, the command |
| `ZXH_BUILD_TESTS` | ON | Unit tests |
| `ZXH_BUILD_BENCH` | OFF | Benchmark; downloads rapidhash, lanehash and xxHash |
| `ZXH_TEST_SANITIZERS` | OFF | Quick tests under ASan and UBSan as well |
| `ZXH_ENABLE_COVERAGE` | OFF | Coverage instrumentation |
| `ZXH_INSTALL` | ON | Install rules |

`ON` defaults become `OFF` when zxhash is a subproject.

## Tests

`make test` builds one executable per backend and lets CTest run the cases in parallel.
Backends the CPU lacks are reported as skipped. To test by hand: `build/zxhash_test_native [case...]`.
