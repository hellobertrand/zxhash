# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic hash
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
# SVE2 is looked for at run time on Linux and Android only: Apple CPUs lack it outside the
# streaming mode of SME, and MSVC cannot compile that backend, nor can older compilers.
set(ZXH_TARGET_ARM64_SVE2 OFF)
set(ZXH_SVE2_FLAGS -march=armv8-a+sve2)
unset(ZXH_COMPILER_ARM64_LINUX CACHE)
check_c_source_compiles("
#if !defined(__aarch64__) || !defined(__linux__) || defined(__AARCH64EB__)
#error not little-endian 64-bit ARM with Linux
#endif
int zxh_arm64_probe;" ZXH_COMPILER_ARM64_LINUX)
if(ZXH_COMPILER_ARM64_LINUX)
    include(CMakePushCheckState)
    cmake_push_check_state(RESET)
    set(CMAKE_REQUIRED_FLAGS "-Werror ${ZXH_SVE2_FLAGS}")
    unset(ZXH_COMPILER_SVE2 CACHE)
    check_c_source_compiles("
#include <arm_sve.h>
#include <sys/auxv.h>
#if !defined(__ARM_FEATURE_SVE2)
#error no SVE2
#endif
unsigned long zxh_sve2_probe(void);
unsigned long zxh_sve2_probe(void) {
    __asm__ volatile(\"umlalb z0.d, z1.s, z2.s\" : : : \"v0\");
    return getauxval(AT_HWCAP2);
}" ZXH_COMPILER_SVE2)
    cmake_pop_check_state()
    if(ZXH_COMPILER_SVE2)
        set(ZXH_TARGET_ARM64_SVE2 ON)
    else()
        message(STATUS "zxhash: the compiler has no SVE2 - the run-time dispatch keeps to NEON.")
    endif()
endif()
# LSX and LASX are looked for at run time on Linux: older compilers cannot compile them.
set(ZXH_TARGET_LOONGARCH_LASX OFF)
unset(ZXH_COMPILER_LOONGARCH_LINUX CACHE)
check_c_source_compiles("
#if !defined(__loongarch64) || !defined(__linux__)
#error not 64-bit LoongArch with Linux
#endif
int zxh_loongarch_probe;" ZXH_COMPILER_LOONGARCH_LINUX)
if(ZXH_COMPILER_LOONGARCH_LINUX)
    include(CMakePushCheckState)
    cmake_push_check_state(RESET)
    set(CMAKE_REQUIRED_FLAGS "-Werror -mlasx")
    unset(ZXH_COMPILER_LASX CACHE)
    check_c_source_compiles("
#include <lasxintrin.h>
#include <lsxintrin.h>
#include <sys/auxv.h>
#if !defined(__loongarch_sx) || !defined(__loongarch_asx)
#error no LASX
#endif
unsigned long zxh_lasx_probe(void* p);
unsigned long zxh_lasx_probe(void* p) {
    __lasx_xvst(__lasx_xvreplgr2vr_d(1), p, 0);
    __lsx_vst(__lsx_vreplgr2vr_d(1), p, 0);
    return getauxval(AT_HWCAP);
}" ZXH_COMPILER_LASX)
    cmake_pop_check_state()
    if(ZXH_COMPILER_LASX)
        set(ZXH_TARGET_LOONGARCH_LASX ON)
    else()
        message(STATUS "zxhash: the compiler has no LASX - no run-time dispatch.")
    endif()
endif()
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

# Probed: GCC rejects it on RISC-V and POWER; Clang 18 and GCC 14 warn on AVX10 CPUs.
set(ZXH_NATIVE_FLAGS "")
if(ZXH_NATIVE_ARCH AND NOT MSVC)
    include(CheckCCompilerFlag)
    include(CMakePushCheckState)
    set(_zxh_probe "int main(void) { return 0; }")
    cmake_push_check_state(RESET)
    set(CMAKE_REQUIRED_FLAGS "-Werror -march=native")
    check_c_source_compiles("${_zxh_probe}" ZXH_MARCH_NATIVE_CLEAN)
    if(NOT ZXH_MARCH_NATIVE_CLEAN)
        set(CMAKE_REQUIRED_FLAGS "-Werror -march=native -mno-avx10.1-256")
        check_c_source_compiles("${_zxh_probe}" ZXH_MARCH_NATIVE_NO_AVX10_CLEAN)
    endif()
    cmake_pop_check_state()

    if(ZXH_MARCH_NATIVE_CLEAN)
        set(ZXH_NATIVE_FLAGS -march=native)
    elseif(ZXH_MARCH_NATIVE_NO_AVX10_CLEAN)
        set(ZXH_NATIVE_FLAGS -march=native -mno-avx10.1-256)
    elseif(NOT CMAKE_COMPILE_WARNING_AS_ERROR)
        check_c_compiler_flag("-march=native" ZXH_HAS_MARCH_NATIVE)
        if(ZXH_HAS_MARCH_NATIVE)
            set(ZXH_NATIVE_FLAGS -march=native)
        endif()
    endif()
    if(NOT ZXH_NATIVE_FLAGS)
        message(STATUS "zxhash: compiler rejects -march=native - ignoring ZXH_NATIVE_ARCH.")
        set(ZXH_NATIVE_ARCH OFF)
    endif()
endif()
