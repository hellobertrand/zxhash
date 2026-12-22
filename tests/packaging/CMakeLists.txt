# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.
#
# Builds a consumer against an INSTALLED zxhash:
#   cmake --install build --prefix <prefix>
#   cmake -S tests/packaging -B build-consumer -DCMAKE_PREFIX_PATH=<prefix>

cmake_minimum_required(VERSION 3.21)
project(zxhash_consumer LANGUAGES C)

find_package(zxhash REQUIRED)
add_executable(consumer consumer.c)
target_link_libraries(consumer PRIVATE zxhash::zxhash)
