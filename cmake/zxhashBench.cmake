# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.
#
# Benchmark against memcpy, rapidhash, lanehash and xxHash, none of which is in this
# repository. By default they are looked for in sibling checkouts of zxc and lanehash,
# and xxhash.h in the system (Debian: libxxhash-dev).

if(ZXH_BUILD_BENCH)
    set(ZXH_RAPIDHASH_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../zxc/src/lib/vendors"
        CACHE PATH "Directory of rapidhash.h")
    set(ZXH_LANEHASH_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../lanehash/lanehash-c"
        CACHE PATH "Directory of lanehash.h and lanehash.c")
    find_path(ZXH_XXHASH_DIR xxhash.h DOC "Directory of xxhash.h")

    foreach(_need "ZXH_RAPIDHASH_DIR|rapidhash.h" "ZXH_LANEHASH_DIR|lanehash.c" "ZXH_XXHASH_DIR|xxhash.h")
        string(REPLACE "|" ";" _need "${_need}")
        list(GET _need 0 _var)
        list(GET _need 1 _file)
        if(NOT EXISTS "${${_var}}/${_file}")
            message(FATAL_ERROR "zxhash: the benchmark needs ${_file}: set -D${_var}=<its directory>")
        endif()
    endforeach()

    add_executable(zxhash_bench tests/bench/bench.c "${ZXH_LANEHASH_DIR}/lanehash.c")
    target_link_libraries(zxhash_bench PRIVATE zxhash::zxhash)
    target_include_directories(zxhash_bench SYSTEM PRIVATE
        "${ZXH_RAPIDHASH_DIR}" "${ZXH_LANEHASH_DIR}" "${ZXH_XXHASH_DIR}")
    target_compile_options(zxhash_bench PRIVATE ${ZXH_NATIVE_FLAGS})
    set_target_properties(zxhash_bench PROPERTIES COMPILE_WARNING_AS_ERROR OFF)
endif()
