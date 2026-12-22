# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.
#
# C standard and warnings.

# Only -D overrides, not a parent project's variable.
if(DEFINED CACHE{CMAKE_C_STANDARD})
    set(CMAKE_C_STANDARD "$CACHE{CMAKE_C_STANDARD}")
else()
    set(CMAKE_C_STANDARD 99)
endif()
set(CMAKE_C_STANDARD_REQUIRED ON)
if(DEFINED CACHE{CMAKE_C_EXTENSIONS})
    set(CMAKE_C_EXTENSIONS "$CACHE{CMAKE_C_EXTENSIONS}")
else()
    set(CMAKE_C_EXTENSIONS OFF)
endif()

# CI turns warnings into errors with CMAKE_COMPILE_WARNING_AS_ERROR, which older
# CMake ignores silently.
if(CMAKE_COMPILE_WARNING_AS_ERROR AND CMAKE_VERSION VERSION_LESS 3.24)
    message(WARNING "CMAKE_COMPILE_WARNING_AS_ERROR needs CMake 3.24+: ignored")
endif()

# The header lands in other people's builds: the "header" targets of zxhashTests.cmake
# compile it with the strictest of these.
set(ZXH_WARNING_FLAGS
    -Wall -Wextra -pedantic -Wshadow -Wformat=2 -Wundef -Wpointer-arith -Wvla -Wcast-qual)
set(ZXH_HEADER_WARNING_FLAGS ${ZXH_WARNING_FLAGS} -Wconversion -Wsign-conversion)

function(zxh_apply_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W3)
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${target} PRIVATE ${ZXH_WARNING_FLAGS})
    endif()
endfunction()
