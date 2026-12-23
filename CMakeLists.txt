# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois.

cmake_minimum_required(VERSION 3.21)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Version extraction from src/lib/zxhash.h; must run before project().
include(zxhashVersion)

project(zxhash
    VERSION ${MAJOR_VER}.${MINOR_VER}.${PATCH_VER}
    LANGUAGES C
    DESCRIPTION "Fast non-cryptographic checksum in a single C header"
)

get_property(ZXH_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(PROJECT_IS_TOP_LEVEL AND NOT ZXH_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE
   AND NOT CMAKE_C_FLAGS MATCHES "[-/]O")
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
    message(STATUS "zxhash: no CMAKE_BUILD_TYPE given, defaulting to Release")
endif()

include(GNUInstallDirs)     # CMAKE_INSTALL_* paths
include(zxhashOptions)         # Build options
include(zxhashPlatform)        # Target architecture, native tuning
include(zxhashCompilerFlags)   # C standard, warnings

# =============================================================================
# Library: one header, nothing to compile
# =============================================================================
add_library(zxhash INTERFACE)

# Carries the same name as the target exported by the installed package, so a
# vendored add_subdirectory() and a find_package(zxhash) are interchangeable.
add_library(zxhash::zxhash ALIAS zxhash)

target_include_directories(zxhash INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/lib>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

include(zxhashDispatch)        # Run-time dispatch (optional library)
include(zxhashTests)           # Unit tests
include(zxhashBench)           # Benchmark against other hashes
include(zxhashInstall)         # Install rules (header, pkg-config, CMake package)
include(zxhashCli)             # zxhsum, the command
include(zxhashFormat)          # clang-format format/format-check targets
include(zxhashSummary)         # Configuration summary
include(zxhashDocs)            # Doxygen 'doc' target
