# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois.
#
# Benchmark against memcpy, rapidhash, lanehash and xxHash, none of which is in this
# repository: they are downloaded from their official repositories. rapidhash and lanehash are
# taken at the HEAD of the default branch, updated each time CMake runs, xxHash at release
# 0.8.4; the benchmark prints the versions used. Setting one of the ZXH_*_DIR variables uses
# that directory instead.

if(ZXH_BUILD_BENCH)
    set(ZXH_RAPIDHASH_DIR "" CACHE PATH "Directory of rapidhash.h (default: download)")
    set(ZXH_LANEHASH_DIR "" CACHE PATH "Directory of lanehash.h and lanehash.c (default: download)")
    set(ZXH_XXHASH_DIR "" CACHE PATH "Directory of xxhash.h (default: download)")

    include(FetchContent)
    find_package(Git QUIET)

    # Short commit of a downloaded repository.
    function(zxh_revision dir out)
        execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${dir}" rev-parse --short=7 HEAD
            OUTPUT_VARIABLE _rev OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        set(${out} "${_rev}" PARENT_SCOPE)
    endfunction()

    # SOURCE_SUBDIR names no CMake project: the files are downloaded, nothing more.
    FetchContent_Declare(rapidhash
        GIT_REPOSITORY https://github.com/Nicoshev/rapidhash.git
        GIT_TAG origin/HEAD
        SOURCE_SUBDIR none)
    FetchContent_Declare(lanehash
        GIT_REPOSITORY https://github.com/ccipherx/lanehash.git
        GIT_TAG origin/HEAD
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
        zxh_revision("${rapidhash_SOURCE_DIR}" _zxh_rapidhash_rev)
    endif()
    set(_zxh_lanehash_dir "${ZXH_LANEHASH_DIR}")
    set(_zxh_lanehash_rev "local")
    if(NOT _zxh_lanehash_dir)
        FetchContent_MakeAvailable(lanehash)
        set(_zxh_lanehash_dir "${lanehash_SOURCE_DIR}/lanehash-c")
        zxh_revision("${lanehash_SOURCE_DIR}" _zxh_lanehash_rev)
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
    target_include_directories(zxhash_bench SYSTEM PRIVATE
        "${_zxh_rapidhash_dir}" "${_zxh_lanehash_dir}" "${_zxh_xxhash_dir}")
    target_compile_options(zxhash_bench PRIVATE ${ZXH_NATIVE_FLAGS})
    target_compile_definitions(zxhash_bench PRIVATE
        BENCH_RAPIDHASH_REV="${_zxh_rapidhash_rev}" BENCH_LANEHASH_REV="${_zxh_lanehash_rev}")
    set_target_properties(zxhash_bench PROPERTIES COMPILE_WARNING_AS_ERROR OFF)
endif()
