# SPDX-License-Identifier: BSD-3-Clause
# ZXH - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.
#
# Builds a consumer against an INSTALLED zxh:
#   cmake --install build --prefix <prefix>
#   cmake -S tests/packaging -B build-consumer -DCMAKE_PREFIX_PATH=<prefix>

cmake_minimum_required(VERSION 3.21)
project(zxh_consumer LANGUAGES C)

find_package(zxh REQUIRED)
add_executable(consumer consumer.c)
target_link_libraries(consumer PRIVATE zxh::zxh)
