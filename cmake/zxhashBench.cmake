# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.
#
# Benchmark against memcpy, rapidhash, lanehash and xxHash, none of which is in this
# repository. rapidhash and lanehash are downloaded from their official repositories, at the
# HEAD of the default branch, updated each time CMake runs; the benchmark prints the commits
# used. xxhash.h comes from the system (Debian: libxxhash-dev). Setting one of the ZXH_*_DIR variables uses that directory instead.

if(ZXH_BUILD_BENCH)
    set(ZXH_RAPIDHASH_DIR "" CACHE PATH "Directory of rapidhash.h (default: download)")
    set(ZXH_LANEHASH_DIR "" CACHE PATH "Directory of lanehash.h and lanehash.c (default: download)")
    find_path(ZXH_XXHASH_DIR xxhash.h DOC "Directory of xxhash.h")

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

    foreach(_file "${_zxh_rapidhash_dir}/rapidhash.h" "${_zxh_lanehash_dir}/lanehash.c"
                  "${ZXH_XXHASH_DIR}/xxhash.h")
        if(NOT EXISTS "${_file}")
            message(FATAL_ERROR "zxhash: the benchmark needs ${_file}: set ZXH_RAPIDHASH_DIR, "
                                "ZXH_LANEHASH_DIR or ZXH_XXHASH_DIR")
        endif()
    endforeach()

    add_executable(zxhash_bench tests/bench/bench.c tests/bench/stream.c "${_zxh_lanehash_dir}/lanehash.c")
    target_link_libraries(zxhash_bench PRIVATE zxhash::zxhash)
    target_include_directories(zxhash_bench SYSTEM PRIVATE
        "${_zxh_rapidhash_dir}" "${_zxh_lanehash_dir}" "${ZXH_XXHASH_DIR}")
    target_compile_options(zxhash_bench PRIVATE ${ZXH_NATIVE_FLAGS})
    target_compile_definitions(zxhash_bench PRIVATE
        BENCH_RAPIDHASH_REV="${_zxh_rapidhash_rev}" BENCH_LANEHASH_REV="${_zxh_lanehash_rev}")
    set_target_properties(zxhash_bench PROPERTIES COMPILE_WARNING_AS_ERROR OFF)
endif()
