# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois.
#
# Optional static library zxhash::dispatch: the functions of zxhash.h with the backend picked at
# run time. Built only when something links to it.

add_library(zxhash_dispatch STATIC EXCLUDE_FROM_ALL src/lib/zxhash_dispatch.c)
add_library(zxhash::dispatch ALIAS zxhash_dispatch)
target_link_libraries(zxhash_dispatch PUBLIC zxhash)
# Hidden: a shared library that links to this one must not export it. Two of them, holding two
# versions of zxhash, could then call each other's and get other results.
set_target_properties(zxhash_dispatch PROPERTIES
    POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
zxh_apply_warnings(zxhash_dispatch)

if(ZXH_TARGET_X86)
    target_compile_definitions(zxhash_dispatch PRIVATE ZXH_DISPATCH_X86)
    foreach(isa avx2 avx512)
        # The same file again: an object library, for flags of its own.
        add_library(zxhash_${isa} OBJECT EXCLUDE_FROM_ALL src/lib/zxhash_dispatch.c)
        target_link_libraries(zxhash_${isa} PRIVATE zxhash)
        target_compile_definitions(zxhash_${isa} PRIVATE ZXH_VARIANT=${isa})
        set_target_properties(zxhash_${isa} PROPERTIES
            POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
        zxh_apply_warnings(zxhash_${isa})
        target_sources(zxhash_dispatch PRIVATE $<TARGET_OBJECTS:zxhash_${isa}>)
    endforeach()
    if(MSVC)
        target_compile_options(zxhash_avx2 PRIVATE /arch:AVX2)
        target_compile_options(zxhash_avx512 PRIVATE /arch:AVX512)
    else()
        target_compile_options(zxhash_avx2 PRIVATE -mavx2)
        target_compile_options(zxhash_avx512 PRIVATE -mavx512f)
    endif()
endif()
