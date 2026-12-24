# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois.
#
# Benchmark against memcpy, rapidhash, lanehash and xxHash, none of which is in this
# repository: they are downloaded from their official repositories, at the releases set below.
# The benchmark prints them. Setting one of the ZXH_*_DIR variables uses that directory instead.

if(ZXH_BUILD_BENCH)
    set(ZXH_RAPIDHASH_DIR "" CACHE PATH "Directory of rapidhash.h (default: download)")
    set(ZXH_LANEHASH_DIR "" CACHE PATH "Directory of lanehash.h and lanehash.c (default: download)")
    set(ZXH_XXHASH_DIR "" CACHE PATH "Directory of xxhash.h (default: download)")

    include(FetchContent)

    # SOURCE_SUBDIR names no CMake project: the files are downloaded, nothing more.
    FetchContent_Declare(rapidhash
        GIT_REPOSITORY https://github.com/Nicoshev/rapidhash.git
        GIT_TAG rapidhash_v3
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR none)
    FetchContent_Declare(lanehash
        GIT_REPOSITORY https://github.com/ccipherx/lanehash.git
        GIT_TAG v0.5.1
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR none)
    FetchContent_Declare(xxhash
        GIT_REPOSITORY https://github.com/Cyan4973/xxHash.git
        GIT_TAG v0.8.4
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR none)
    set(_zxh_rapidhash_dir "${ZXH_RAPIDHASH_DIR}")
    set(_zxh_rapidhash_rev "local")
    if(NOT _zxh_rapidhash_dir)
        FetchContent_MakeAvailable(rapidhash)
        set(_zxh_rapidhash_dir "${rapidhash_SOURCE_DIR}")
        set(_zxh_rapidhash_rev "v3")
    endif()
    set(_zxh_lanehash_dir "${ZXH_LANEHASH_DIR}")
    set(_zxh_lanehash_rev "local")
    if(NOT _zxh_lanehash_dir)
        FetchContent_MakeAvailable(lanehash)
        set(_zxh_lanehash_dir "${lanehash_SOURCE_DIR}/lanehash-c")
        set(_zxh_lanehash_rev "v0.5.1")
    endif()

    set(_zxh_xxhash_dir "${ZXH_XXHASH_DIR}")
    if(NOT _zxh_xxhash_dir)
        FetchContent_MakeAvailable(xxhash)
        set(_zxh_xxhash_dir "${xxhash_SOURCE_DIR}")
    endif()

    foreach(_file "${_zxh_rapidhash_dir}/rapidhash.h" "${_zxh_lanehash_dir}/lanehash.c"
                  "${_zxh_xxhash_dir}/xxhash.h")
        if(NOT EXISTS "${_file}")
            message(FATAL_ERROR "zxhash: the benchmark needs ${_file}: set ZXH_RAPIDHASH_DIR, "
                                "ZXH_LANEHASH_DIR or ZXH_XXHASH_DIR")
        endif()
    endforeach()

    add_executable(zxhash_bench tests/bench/bench.c tests/bench/stream.c "${_zxh_lanehash_dir}/lanehash.c")
    target_link_libraries(zxhash_bench PRIVATE zxhash::zxhash)
    if(NOT WIN32)
        target_link_libraries(zxhash_bench PRIVATE m)
    endif()
    target_include_directories(zxhash_bench SYSTEM PRIVATE
        "${_zxh_rapidhash_dir}" "${_zxh_lanehash_dir}" "${_zxh_xxhash_dir}")
    target_compile_options(zxhash_bench PRIVATE ${ZXH_NATIVE_FLAGS})
    target_compile_definitions(zxhash_bench PRIVATE
        BENCH_RAPIDHASH_REV="${_zxh_rapidhash_rev}" BENCH_LANEHASH_REV="${_zxh_lanehash_rev}")
    set_target_properties(zxhash_bench PROPERTIES COMPILE_WARNING_AS_ERROR OFF)
endif()
