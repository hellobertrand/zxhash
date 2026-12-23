# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois.
#
# Target architecture detection and native tuning.

set(ZXH_TARGET_X86 OFF)
include(CheckCSourceCompiles)
# Compile only, no link. The compiler knows better than CMAKE_SYSTEM_PROCESSOR (-m32, Rosetta).
# ARM64EC defines the x86-64 macros too, but has no AVX flags.
set(_zxh_try_type "${CMAKE_TRY_COMPILE_TARGET_TYPE}")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
unset(ZXH_COMPILER_X86_64 CACHE)  # rerun: target flags may have changed
check_c_source_compiles("
#if (!defined(__x86_64__) && !defined(_M_X64)) || defined(_M_ARM64EC) || defined(__arm64ec__)
#error not x86-64
#endif
int zxh_x86_64_probe;" ZXH_COMPILER_X86_64)
set(CMAKE_TRY_COMPILE_TARGET_TYPE "${_zxh_try_type}")
if(ZXH_COMPILER_X86_64)
    set(ZXH_TARGET_X86 ON)
endif()

if(ZXH_NATIVE_ARCH)
    if(CMAKE_CROSSCOMPILING OR (APPLE AND CMAKE_OSX_ARCHITECTURES AND
                                NOT CMAKE_OSX_ARCHITECTURES STREQUAL CMAKE_HOST_SYSTEM_PROCESSOR))
        message(STATUS "zxhash: the target is not the build host - ignoring ZXH_NATIVE_ARCH.")
        set(ZXH_NATIVE_ARCH OFF)
    endif()
endif()

# Probed: GCC rejects -march=native on RISC-V and POWER.
set(ZXH_NATIVE_FLAGS "")
if(ZXH_NATIVE_ARCH AND NOT MSVC)
    include(CheckCCompilerFlag)
    check_c_compiler_flag("-march=native" ZXH_HAS_MARCH_NATIVE)
    if(ZXH_HAS_MARCH_NATIVE)
        set(ZXH_NATIVE_FLAGS -march=native)
    else()
        message(STATUS "zxhash: compiler rejects -march=native - ignoring ZXH_NATIVE_ARCH.")
        set(ZXH_NATIVE_ARCH OFF)
    endif()
endif()
