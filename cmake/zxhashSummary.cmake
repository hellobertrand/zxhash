# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois.
#
# Configuration summary.

message(STATUS "")
message(STATUS "zxhash Configuration Summary:")
message(STATUS "  Version:        ${PROJECT_VERSION}")
if(PROJECT_IS_TOP_LEVEL)
    message(STATUS "  Build Mode:     Standalone")
else()
    message(STATUS "  Build Mode:     Embedded (vendored in ${CMAKE_PROJECT_NAME})")
endif()
message(STATUS "  Library Type:   Header-only")
message(STATUS "  Native Arch:    ${ZXH_NATIVE_ARCH}")
message(STATUS "  Build zxhsum:   ${ZXH_BUILD_CLI}")
message(STATUS "  Build Tests:    ${ZXH_BUILD_TESTS}")
message(STATUS "  Build Bench:    ${ZXH_BUILD_BENCH}")
message(STATUS "  Install Rules:  ${ZXH_INSTALL}")
message(STATUS "")
