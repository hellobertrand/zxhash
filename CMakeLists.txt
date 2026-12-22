# SPDX-License-Identifier: BSD-3-Clause
# ZXH - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.

cmake_minimum_required(VERSION 3.21)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Version extraction from src/lib/zxh.h; must run before project().
include(zxhVersion)

project(zxh
    VERSION ${MAJOR_VER}.${MINOR_VER}.${PATCH_VER}
    LANGUAGES C
    DESCRIPTION "Fast non-cryptographic checksum in a single C header"
)

get_property(ZXH_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(PROJECT_IS_TOP_LEVEL AND NOT ZXH_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE
   AND NOT CMAKE_C_FLAGS MATCHES "[-/]O")
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
    message(STATUS "zxh: no CMAKE_BUILD_TYPE given, defaulting to Release")
endif()

include(GNUInstallDirs)     # CMAKE_INSTALL_* paths
include(zxhOptions)         # Build options
include(zxhPlatform)        # Target architecture, native tuning
include(zxhCompilerFlags)   # C standard, warnings

# =============================================================================
# Library: one header, nothing to compile
# =============================================================================
add_library(zxh INTERFACE)

# Carries the same name as the target exported by the installed package, so a
# vendored add_subdirectory() and a find_package(zxh) are interchangeable.
add_library(zxh::zxh ALIAS zxh)

target_include_directories(zxh INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/lib>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

include(zxhTests)           # Unit tests
include(zxhBench)           # Benchmark against other hashes
include(zxhInstall)         # Install rules (header, pkg-config, CMake package)
include(zxhFormat)          # clang-format format/format-check targets
include(zxhSummary)         # Configuration summary
include(zxhDocs)            # Doxygen 'doc' target
