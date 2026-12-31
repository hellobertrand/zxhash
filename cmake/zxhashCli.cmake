# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic hash
#
# Copyright (c) Bertrand Lebonnois.
#
# zxhsum, the command: build, installation and test.

if(ZXH_BUILD_CLI AND NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
    add_executable(zxhsum src/cli/zxhsum.c)
    target_link_libraries(zxhsum PRIVATE zxhash::dispatch)
    zxh_apply_warnings(zxhsum)
    # For -T, which changes nothing where there are no threads. Windows has its own.
    if(NOT WIN32)
        find_package(Threads)
        if(CMAKE_USE_PTHREADS_INIT)
            target_link_libraries(zxhsum PRIVATE Threads::Threads)
            target_compile_definitions(zxhsum PRIVATE ZXHSUM_PTHREAD)
        endif()
    endif()
    if(ZXH_ENABLE_COVERAGE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(zxhsum PRIVATE --coverage)
        target_link_options(zxhsum PRIVATE --coverage)
    endif()
    # Unicode arguments (wmain), with their wildcards expanded.
    if(MSVC)
        target_link_options(zxhsum PRIVATE wsetargv.obj)
    elseif(MINGW)
        target_link_options(zxhsum PRIVATE -municode)
    endif()

    if(ZXH_INSTALL)
        install(TARGETS zxhsum RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
        if(NOT WIN32)
            install(FILES src/cli/zxhsum.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
        endif()
    endif()

    if(ZXH_BUILD_TESTS)
        # The test runs cmake, which runs zxhsum: CTest does not add these to zxhsum itself.
        set(zxhsum_launcher ${CMAKE_TEST_LAUNCHER} ${CMAKE_CROSSCOMPILING_EMULATOR})
        add_test(NAME zxhsum COMMAND ${CMAKE_COMMAND}
            "-DZXHSUM=$<TARGET_FILE:zxhsum>" "-DEMULATOR=${zxhsum_launcher}"
            "-DDIR=${CMAKE_CURRENT_BINARY_DIR}/zxhsum-test"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli/zxhsum.cmake")
        set_tests_properties(zxhsum PROPERTIES LABELS quick)
    endif()
endif()
