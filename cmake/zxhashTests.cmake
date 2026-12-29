# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic hash
#
# Copyright (c) Bertrand Lebonnois.
#
# Unit tests: one executable per backend, one CTest test per case.
#
# The native build runs every case. The others only have to match the reference
# implementation, which the cases labelled "quick" check.

if(ZXH_BUILD_TESTS)
    if(PROJECT_IS_TOP_LEVEL)
        enable_testing()
    endif()

    set(ZXH_QUICK_CASES known_answers reference streaming)
    set(ZXH_FULL_CASES corruption planted factors long_runs lengths avalanche
        birthday_16 birthday_64 birthday_256 birthday_1024 birthday_4096)

    # zxh_add_test(<backend> [FULL] [OPTIONS <flags>...] [DEFINITIONS <macros>...])
    function(zxh_add_test backend)
        cmake_parse_arguments(ARG "FULL" "" "OPTIONS;DEFINITIONS" ${ARGN})
        set(target zxhash_test_${backend})
        add_executable(${target} tests/unit/test.c)
        target_link_libraries(${target} PRIVATE zxhash::zxhash)
        zxh_apply_warnings(${target})
        target_compile_options(${target} PRIVATE ${ARG_OPTIONS})
        target_link_options(${target} PRIVATE ${ARG_OPTIONS})
        target_compile_definitions(${target} PRIVATE ${ARG_DEFINITIONS})
        if(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
            target_link_options(${target} PRIVATE -sALLOW_MEMORY_GROWTH)
        endif()
        if(ZXH_ENABLE_COVERAGE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(${target} PRIVATE --coverage)
            target_link_options(${target} PRIVATE --coverage)
        endif()
        set(cases ${ZXH_QUICK_CASES})
        if(ARG_FULL)
            list(APPEND cases ${ZXH_FULL_CASES})
        endif()
        foreach(case IN LISTS cases)
            add_test(NAME ${backend}.${case} COMMAND ${target} ${case})
            set_tests_properties(${backend}.${case} PROPERTIES SKIP_RETURN_CODE 77)
            if(case IN_LIST ZXH_QUICK_CASES)
                set_tests_properties(${backend}.${case} PROPERTIES LABELS quick)
            endif()
        endforeach()
    endfunction()

    zxh_add_test(native FULL OPTIONS ${ZXH_NATIVE_FLAGS})
    zxh_add_test(scalar DEFINITIONS ZXH_SCALAR)
    zxh_add_test(noint128 DEFINITIONS ZXH_SCALAR ZXH_NO_INT128)

    # A CPU without the instructions makes the test report "skipped".
    if(ZXH_TARGET_X86)
        zxh_add_test(sse2)
        if(MSVC)
            zxh_add_test(avx2 OPTIONS /arch:AVX2)
            zxh_add_test(avx512 OPTIONS /arch:AVX512)
        else()
            zxh_add_test(avx2 OPTIONS -mavx2)
            zxh_add_test(avx512 OPTIONS -mavx512f)
        endif()
    elseif(ZXH_TARGET_ARM64_SVE2)
        zxh_add_test(sve2 OPTIONS ${ZXH_SVE2_FLAGS})
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
        zxh_add_test(wasm_simd128 OPTIONS -msimd128)
    endif()

    if(ZXH_TEST_SANITIZERS AND NOT ZXH_ENABLE_COVERAGE AND NOT CMAKE_CROSSCOMPILING
       AND NOT WIN32 AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        include(CMakePushCheckState)
        set(ZXH_SANITIZE_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=all)
        cmake_push_check_state(RESET)
        string(REPLACE ";" " " CMAKE_REQUIRED_FLAGS "${ZXH_SANITIZE_FLAGS}")
        check_c_source_compiles("int main(void) { return 0; }" ZXH_HAS_SANITIZERS)
        cmake_pop_check_state()
        if(ZXH_HAS_SANITIZERS)
            zxh_add_test(sanitize OPTIONS ${ZXH_SANITIZE_FLAGS} -g)
        endif()
    endif()

    # Run-time dispatch: every variant this CPU can run.
    add_executable(zxhash_test_dispatch tests/unit/dispatch.c)
    target_link_libraries(zxhash_test_dispatch PRIVATE zxhash::dispatch)
    zxh_apply_warnings(zxhash_test_dispatch)
    if(ZXH_TARGET_X86)
        target_compile_definitions(zxhash_test_dispatch PRIVATE ZXH_DISPATCH_X86)
    elseif(ZXH_TARGET_ARM64_SVE2)
        target_compile_definitions(zxhash_test_dispatch PRIVATE ZXH_DISPATCH_ARM64)
    endif()
    add_test(NAME dispatch COMMAND zxhash_test_dispatch)
    set_tests_properties(dispatch PROPERTIES LABELS quick)

    # The header alone, under the strictest warnings, as C and as C++.
    add_library(zxhash_header_c OBJECT tests/packaging/consumer.c)
    target_link_libraries(zxhash_header_c PRIVATE zxhash::zxhash)
    if(NOT MSVC)
        target_compile_options(zxhash_header_c PRIVATE ${ZXH_HEADER_WARNING_FLAGS})
    endif()
    include(CheckLanguage)
    check_language(CXX)
    if(CMAKE_CXX_COMPILER)
        enable_language(CXX)
        add_library(zxhash_header_cxx OBJECT tests/packaging/consumer.cc)
        target_link_libraries(zxhash_header_cxx PRIVATE zxhash::zxhash)
        target_compile_features(zxhash_header_cxx PRIVATE cxx_std_11)
        if(NOT MSVC)
            target_compile_options(zxhash_header_cxx PRIVATE ${ZXH_HEADER_WARNING_FLAGS})
        endif()
    endif()
endif()
