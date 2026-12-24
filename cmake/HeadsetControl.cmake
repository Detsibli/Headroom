# HeadsetControl is the program Headroom runs to talk to headsets. By default
# Headroom's build downloads it, builds it and installs it along with Headroom,
# so one install gets both. Configure with -DHEADROOM_BUNDLE_HEADSETCONTROL=OFF
# to use a HeadsetControl you installed yourself.

option(HEADROOM_BUNDLE_HEADSETCONTROL "Download, build and install HeadsetControl along with Headroom" ON)

# udev reads rules from /usr/lib, /usr/local/lib and /etc
set(HEADROOM_UDEV_RULES_DIR "lib/udev/rules.d" CACHE PATH "Where udev rules are installed (relative paths are under the install prefix)")

# Lets the signed-in user read the headset's volume wheel, for the Game/Chat dial
install(FILES ${CMAKE_SOURCE_DIR}/udev/70-headroom-wheel.rules DESTINATION ${HEADROOM_UDEV_RULES_DIR})

if(HEADROOM_BUNDLE_HEADSETCONTROL)
    set(HEADROOM_HEADSETCONTROL_VERSION "4.3.0")
    set(HEADROOM_HEADSETCONTROL_SHA256 "d05f9e18e8d2783109c54efe4e77ad1765b008f2ee13a028521ad37fe3e2a2b9")

    # Fail here, with what to install, rather than halfway through the build
    find_path(HEADROOM_HIDAPI_HEADER hidapi.h PATH_SUFFIXES hidapi)
    if(NOT HEADROOM_HIDAPI_HEADER)
        message(FATAL_ERROR
            "HeadsetControl needs hidapi to build. Install it (Debian/Ubuntu: sudo apt install libhidapi-dev; "
            "Fedora: sudo dnf install hidapi-devel; Arch: sudo pacman -S hidapi), "
            "or configure with -DHEADROOM_BUNDLE_HEADSETCONTROL=OFF to use a HeadsetControl you installed yourself.")
    endif()
    find_program(HEADROOM_PATCH_EXECUTABLE patch REQUIRED)

    include(ExternalProject)
    # The release's source tarball carries HeadsetControl in 3rdparty/, so it builds
    # offline. Packagers can also point this at a tarball they downloaded.
    set(HEADROOM_HEADSETCONTROL_DEFAULT_URL "https://github.com/Sapd/HeadsetControl/archive/refs/tags/${HEADROOM_HEADSETCONTROL_VERSION}.tar.gz")
    if(EXISTS "${CMAKE_SOURCE_DIR}/3rdparty/HeadsetControl-${HEADROOM_HEADSETCONTROL_VERSION}.tar.gz")
        set(HEADROOM_HEADSETCONTROL_DEFAULT_URL "${CMAKE_SOURCE_DIR}/3rdparty/HeadsetControl-${HEADROOM_HEADSETCONTROL_VERSION}.tar.gz")
    endif()
    set(HEADROOM_HEADSETCONTROL_URL "${HEADROOM_HEADSETCONTROL_DEFAULT_URL}"
        CACHE STRING "Where to get HeadsetControl's source tarball (a URL or a local file)")

    ExternalProject_Add(headsetcontrol_bundled
        URL "${HEADROOM_HEADSETCONTROL_URL}"
        URL_HASH "SHA256=${HEADROOM_HEADSETCONTROL_SHA256}"
        DOWNLOAD_NAME "HeadsetControl-${HEADROOM_HEADSETCONTROL_VERSION}.tar.gz"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        # Solid light colors on the Logitech G733 (Headroom's Lighting section)
        PATCH_COMMAND ${HEADROOM_PATCH_EXECUTABLE} -p1 -i ${CMAKE_SOURCE_DIR}/3rdparty/headsetcontrol-g733-light-color.patch
        CMAKE_ARGS
            -DCMAKE_BUILD_TYPE=Release
            -DHEADSETCONTROL_VERSION=${HEADROOM_HEADSETCONTROL_VERSION}
            -DBUILD_UNIT_TESTS=OFF
        # Libraries built into the same prefix first, like hidapi in a Flatpak's /app
        CMAKE_CACHE_ARGS
            "-DCMAKE_PREFIX_PATH:STRING=${CMAKE_INSTALL_PREFIX};${CMAKE_PREFIX_PATH}"
        BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --target headsetcontrol udevrules
        INSTALL_COMMAND ""
        BUILD_BYPRODUCTS <BINARY_DIR>/headsetcontrol <BINARY_DIR>/70-headsets.rules
    )
    ExternalProject_Get_Property(headsetcontrol_bundled BINARY_DIR)

    install(PROGRAMS ${BINARY_DIR}/headsetcontrol DESTINATION ${KDE_INSTALL_BINDIR})
    # Lets the signed-in user talk to supported headsets without root
    install(FILES ${BINARY_DIR}/70-headsets.rules DESTINATION ${HEADROOM_UDEV_RULES_DIR})

    # The app looks here first (see headsetkontrolconfig.cpp)
    set(HEADROOM_BUNDLED_HEADSETCONTROL "${KDE_INSTALL_FULL_BINDIR}/headsetcontrol")
endif()

# New udev rules count once udev reloads; installing to a staging folder
# (DESTDIR, for packages) leaves that to the package's own scripts
install(CODE [[
    if("$ENV{DESTDIR}" STREQUAL "")
        find_program(HEADROOM_UDEVADM udevadm)
        if(HEADROOM_UDEVADM)
            message(STATUS "Reloading udev rules")
            execute_process(COMMAND ${HEADROOM_UDEVADM} control --reload ERROR_QUIET RESULT_VARIABLE reloaded)
            if(reloaded EQUAL 0)
                execute_process(COMMAND ${HEADROOM_UDEVADM} trigger --action=change --subsystem-match=hidraw ERROR_QUIET)
                execute_process(COMMAND ${HEADROOM_UDEVADM} trigger --action=change --subsystem-match=input ERROR_QUIET)
            endif()
        endif()
    endif()
]])
