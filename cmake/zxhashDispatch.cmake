# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic hash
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

# The same file again: an object library, for flags of its own.
function(zxh_add_variant isa)
    add_library(zxhash_${isa} OBJECT EXCLUDE_FROM_ALL src/lib/zxhash_dispatch.c)
    target_link_libraries(zxhash_${isa} PRIVATE zxhash)
    target_compile_definitions(zxhash_${isa} PRIVATE ZXH_VARIANT=${isa})
    set_target_properties(zxhash_${isa} PROPERTIES
        POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
    zxh_apply_warnings(zxhash_${isa})
    target_compile_options(zxhash_${isa} PRIVATE ${ARGN})
    target_sources(zxhash_dispatch PRIVATE $<TARGET_OBJECTS:zxhash_${isa}>)
endfunction()

if(ZXH_TARGET_X86)
    target_compile_definitions(zxhash_dispatch PRIVATE ZXH_DISPATCH_X86)
    if(MSVC)
        zxh_add_variant(avx2 /arch:AVX2)
        zxh_add_variant(avx512 /arch:AVX512)
    else()
        zxh_add_variant(avx2 -mavx2)
        zxh_add_variant(avx512 -mavx512f)
    endif()
elseif(ZXH_TARGET_ARM64_SVE2)
    target_compile_definitions(zxhash_dispatch PRIVATE ZXH_DISPATCH_ARM64)
    zxh_add_variant(sve2 ${ZXH_SVE2_FLAGS})
elseif(ZXH_TARGET_LOONGARCH_LASX)
    target_compile_definitions(zxhash_dispatch PRIVATE ZXH_DISPATCH_LOONGARCH)
    zxh_add_variant(lsx -mlsx)
    zxh_add_variant(lasx -mlasx)
endif()
