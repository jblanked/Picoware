#
# SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
#
# SPDX-License-Identifier: MIT
# Packaging and install layout for CardputerZero Debian builds.

include(GNUInstallDirs)

set(APP_DISPLAY_NAME "Picoware-Zero" CACHE STRING "Human-readable application name used by launchers and package filename")
set(APP_DEBIAN_REVISION "rev1" CACHE STRING "Debian package revision/vendor suffix")
set(APP_DEBIAN_ARCHITECTURE "arm64" CACHE STRING "Debian package architecture")
set(APP_MAINTAINER "JBlanked <82678820+jblanked@users.noreply.github.com>" CACHE STRING "Debian package maintainer")
set(APP_PACKAGE_DESCRIPTION "Picoware Zero LVGL application" CACHE STRING "Debian package summary")
set(APP_INSTALL_SYSTEMD_SERVICE ON CACHE BOOL "Install a systemd service file for embedded deployments")

set(APP_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/package")
configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/templates/app.desktop.in"
    "${APP_GENERATED_DIR}/${PROJECT_NAME}.desktop"
    @ONLY
)

if(APP_INSTALL_SYSTEMD_SERVICE)
    configure_file(
        "${CMAKE_CURRENT_LIST_DIR}/templates/app.service.in"
        "${APP_GENERATED_DIR}/${PROJECT_NAME}.service"
        @ONLY
    )
endif()

install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/config/picoware-zero.conf"
    DESTINATION "/etc"
)

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/${APP_NAME}/audio"
    PATTERN ".DS_Store" EXCLUDE
)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/${APP_NAME}/fonts"
    PATTERN ".DS_Store" EXCLUDE
)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/${APP_NAME}/images"
    PATTERN ".DS_Store" EXCLUDE
)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/APPLaunch/share/images"
    FILES_MATCHING
    PATTERN "picoware*.png"
)

install(FILES "${APP_GENERATED_DIR}/${PROJECT_NAME}.desktop"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/APPLaunch/applications"
)

if(APP_INSTALL_SYSTEMD_SERVICE)
    install(FILES "${APP_GENERATED_DIR}/${PROJECT_NAME}.service"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/systemd/system"
    )
endif()

install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
    DESTINATION "${CMAKE_INSTALL_DOCDIR}"
)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/LICENSE.txt"
    DESTINATION "${CMAKE_INSTALL_DOCDIR}"
    RENAME "third-party-assets-license.txt"
)

# Picoware payload: the aarch64 runtime binary and the repository tree the
# runtime seeds the SD card from.
set(APP_PICOWARE_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../..")
set(APP_PICOWARE_RUNTIME_FILE "" CACHE FILEPATH "Built aarch64 micropython runtime to install")
if(NOT APP_PICOWARE_RUNTIME_FILE)
    set(APP_PICOWARE_RUNTIME_FILE "${APP_PICOWARE_REPO_ROOT}/builds/MicroPython/device/micropython")
endif()
set(APP_PICOWARE_PAYLOAD_DIR "${CMAKE_INSTALL_DATADIR}/picoware_zero/picoware")

if(APP_PICOWARE_RUNTIME_FILE AND EXISTS "${APP_PICOWARE_RUNTIME_FILE}")
    install(PROGRAMS "${APP_PICOWARE_RUNTIME_FILE}"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/picoware_zero"
        RENAME "micropython"
    )
endif()

install(DIRECTORY "${APP_PICOWARE_REPO_ROOT}/simulator"
    DESTINATION "${APP_PICOWARE_PAYLOAD_DIR}"
    PATTERN "venv" EXCLUDE
    PATTERN ".DS_Store" EXCLUDE
)
install(FILES "${APP_PICOWARE_REPO_ROOT}/src/MicroPython/main.py"
    DESTINATION "${APP_PICOWARE_PAYLOAD_DIR}/src/MicroPython"
)
install(DIRECTORY "${APP_PICOWARE_REPO_ROOT}/src/MicroPython/picoware"
    DESTINATION "${APP_PICOWARE_PAYLOAD_DIR}/src/MicroPython"
    PATTERN ".DS_Store" EXCLUDE
)
install(DIRECTORY "${APP_PICOWARE_REPO_ROOT}/src/MicroPython/font"
    DESTINATION "${APP_PICOWARE_PAYLOAD_DIR}/src/MicroPython"
    FILES_MATCHING REGEX "/font[0-9]+\\.c$"
)
install(DIRECTORY "${APP_PICOWARE_REPO_ROOT}/src/MicroPython/ghouls/Ghouls/src/assets"
    DESTINATION "${APP_PICOWARE_PAYLOAD_DIR}/src/MicroPython/ghouls/Ghouls/src"
    PATTERN ".DS_Store" EXCLUDE
)
install(DIRECTORY "${APP_PICOWARE_REPO_ROOT}/src/MicroPython/PicoGTA/PicoGTA/src/assets"
    DESTINATION "${APP_PICOWARE_PAYLOAD_DIR}/src/MicroPython/PicoGTA/PicoGTA/src"
    PATTERN ".DS_Store" EXCLUDE
)
install(DIRECTORY "${APP_PICOWARE_REPO_ROOT}/builds/MicroPython/apps_unfrozen"
    DESTINATION "${APP_PICOWARE_PAYLOAD_DIR}/builds/MicroPython"
    PATTERN ".DS_Store" EXCLUDE
)
install(DIRECTORY "${APP_PICOWARE_REPO_ROOT}/builds/MicroPython/assets"
    DESTINATION "${APP_PICOWARE_PAYLOAD_DIR}/builds/MicroPython"
    PATTERN ".DS_Store" EXCLUDE
)
install(DIRECTORY "${APP_PICOWARE_REPO_ROOT}/builds/MicroPython/c"
    DESTINATION "${APP_PICOWARE_PAYLOAD_DIR}/builds/MicroPython"
    PATTERN ".DS_Store" EXCLUDE
)
install(DIRECTORY "${APP_PICOWARE_REPO_ROOT}/builds/MicroPython/scripts"
    DESTINATION "${APP_PICOWARE_PAYLOAD_DIR}/builds/MicroPython"
    PATTERN ".DS_Store" EXCLUDE
)
install(DIRECTORY "${APP_PICOWARE_REPO_ROOT}/builds/MicroPython/mmbasic"
    DESTINATION "${APP_PICOWARE_PAYLOAD_DIR}/builds/MicroPython"
    PATTERN ".DS_Store" EXCLUDE
)

set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_OUTPUT_FILE_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/dist")
set(CPACK_PACKAGE_NAME "${APP_DISPLAY_NAME}")
set(CPACK_PACKAGE_VENDOR "${APP_MAINTAINER}")
set(CPACK_PACKAGE_CONTACT "${APP_MAINTAINER}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${APP_PACKAGE_DESCRIPTION}")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME "${APP_DISPLAY_NAME}_${PROJECT_VERSION}_${APP_DEBIAN_REVISION}_${APP_DEBIAN_ARCHITECTURE}")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/LICENSE.txt")

string(TOLOWER "${APP_DISPLAY_NAME}" APP_DEBIAN_PACKAGE_NAME)
string(REGEX REPLACE "[^a-z0-9+.-]" "-" APP_DEBIAN_PACKAGE_NAME "${APP_DEBIAN_PACKAGE_NAME}")
set(CPACK_DEBIAN_PACKAGE_NAME "${APP_DEBIAN_PACKAGE_NAME}")
set(CPACK_DEBIAN_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_DEBIAN_PACKAGE_RELEASE "${APP_DEBIAN_REVISION}")
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "${APP_DEBIAN_ARCHITECTURE}")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${APP_MAINTAINER}")
set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(APP_DEBIAN_DEPENDS "libc6, libstdc++6, libgcc-s1, libfreetype6, libpng16-16, libjpeg62-turbo, zlib1g")
if(FMT_INCLUDE_DIR AND FMT_LIBRARY)
    string(APPEND APP_DEBIAN_DEPENDS ", libfmt10")
endif()
set(CPACK_DEBIAN_PACKAGE_DEPENDS "${APP_DEBIAN_DEPENDS}")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS OFF)
set(CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION TRUE)

configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/templates/conffiles.in"
    "${APP_GENERATED_DIR}/conffiles"
    @ONLY
)
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${APP_GENERATED_DIR}/conffiles")

include(CPack)
