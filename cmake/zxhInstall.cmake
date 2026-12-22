# SPDX-License-Identifier: BSD-3-Clause
# ZXH - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.
#
# Installation: header, pkg-config and the CMake package for find_package(zxh).

if(ZXH_INSTALL)
    # Nothing here depends on the architecture: share/, not lib/.
    set(ZXH_PKGCONFIG_DIR "${CMAKE_INSTALL_DATADIR}/pkgconfig")
    set(ZXH_CMAKE_DIR "${CMAKE_INSTALL_DATADIR}/cmake/zxh")
    if(IS_ABSOLUTE "${CMAKE_INSTALL_INCLUDEDIR}")
        set(ZXH_PKGCONFIG_INCLUDEDIR "${CMAKE_INSTALL_INCLUDEDIR}")
    else()
        set(ZXH_PKGCONFIG_INCLUDEDIR "\${prefix}/${CMAKE_INSTALL_INCLUDEDIR}")
    endif()
    if(IS_ABSOLUTE "${ZXH_PKGCONFIG_DIR}")
        set(ZXH_PKGCONFIG_PREFIX "${CMAKE_INSTALL_PREFIX}")
    else()
        file(RELATIVE_PATH ZXH_PKGCONFIG_PREFIX
             "${CMAKE_INSTALL_PREFIX}/${ZXH_PKGCONFIG_DIR}" "${CMAKE_INSTALL_PREFIX}")
        string(REGEX REPLACE "/+$" "" ZXH_PKGCONFIG_PREFIX "${ZXH_PKGCONFIG_PREFIX}")
        set(ZXH_PKGCONFIG_PREFIX "\${pcfiledir}/${ZXH_PKGCONFIG_PREFIX}")
    endif()

    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/libzxh.pc.in ${CMAKE_CURRENT_BINARY_DIR}/libzxh.pc @ONLY)

    install(TARGETS zxh EXPORT zxh-targets)
    install(FILES src/lib/zxh.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/libzxh.pc DESTINATION ${ZXH_PKGCONFIG_DIR})

    # CMake package config files for find_package(zxh)
    include(CMakePackageConfigHelpers)

    install(EXPORT zxh-targets
        FILE zxh-targets.cmake
        NAMESPACE zxh::
        DESTINATION ${ZXH_CMAKE_DIR}
    )

    configure_package_config_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/zxhConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/zxhConfig.cmake
        INSTALL_DESTINATION ${ZXH_CMAKE_DIR}
    )

    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/zxhConfigVersion.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
        ARCH_INDEPENDENT
    )

    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/zxhConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/zxhConfigVersion.cmake
        DESTINATION ${ZXH_CMAKE_DIR}
    )
endif()
