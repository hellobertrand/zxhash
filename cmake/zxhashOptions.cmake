# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.
#
# Build options. The library is one header: they only concern the tests and the benchmark.

option(ZXH_NATIVE_ARCH "Build the native test and the benchmark with -march=native"
       ${PROJECT_IS_TOP_LEVEL})
option(ZXH_BUILD_TESTS "Build unit tests" ${PROJECT_IS_TOP_LEVEL})
option(ZXH_BUILD_BENCH "Build the benchmark (downloads rapidhash and lanehash, needs xxhash.h)" OFF)
option(ZXH_INSTALL "Generate install rules (header, pkg-config, CMake package)"
       ${PROJECT_IS_TOP_LEVEL})
option(ZXH_TEST_SANITIZERS "Also run the quick tests under ASan and UBSan, where available" ON)
option(ZXH_ENABLE_COVERAGE "Enable code coverage generation" OFF)
