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

## pkg-config

```bash
cc app.c $(pkg-config --cflags libzxhash)
```

## Build options

They only concern the tests and the benchmark.

| Option | Default | Effect |
|---|---|---|
| `ZXH_NATIVE_ARCH` | ON | `-march=native` for the `native` test and the benchmark |
| `ZXH_BUILD_TESTS` | ON | Unit tests |
| `ZXH_BUILD_BENCH` | OFF | Benchmark; needs `ZXH_RAPIDHASH_DIR`, `ZXH_LANEHASH_DIR`, `ZXH_XXHASH_DIR` |
| `ZXH_TEST_SANITIZERS` | ON | Quick tests under ASan and UBSan as well |
| `ZXH_ENABLE_COVERAGE` | OFF | Coverage instrumentation |
| `ZXH_INSTALL` | ON | Install rules |

`ON` defaults, `ZXH_TEST_SANITIZERS` aside, become `OFF` when zxhash is a subproject.

## Tests

`make test` builds one executable per backend and lets CTest run the cases in parallel.
Backends the CPU lacks are reported as skipped. To test by hand: `build/zxhash_test_native [case...]`.
