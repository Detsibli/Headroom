# Debian/Ubuntu and Fedora packages, made with CPack. From a build configured with
# -DCMAKE_INSTALL_PREFIX=/usr:  cpack -G DEB  or  cpack -G RPM
# The release workflow (.github/workflows/build.yml) does this for each distribution.

set(CPACK_PACKAGE_NAME "headroom")
set(CPACK_PACKAGE_VENDOR "Detsibli")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Headset control for KDE Plasma: battery, lights, sidetone and a Game/Chat wheel")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/Detsibli")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE")
set(CPACK_STRIP_FILES ON)

# The release workflow sets this to the Ubuntu it built on, like "ubuntu26.04"
set(HEADROOM_PACKAGE_DISTRO "" CACHE STRING "Distribution name for the package file name")

set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Detsibli <https://github.com/Detsibli>")
set(CPACK_DEBIAN_PACKAGE_SECTION "sound")
# The summary above is the first line; CPack indents these and turns the blank line into " ."
set(CPACK_DEBIAN_PACKAGE_DESCRIPTION "Headroom shows a wireless headset's battery and lets you set its lights,
sidetone and virtual surround, with profiles to switch between setups.
Its volume wheel can balance game audio against voice chat, and chat apps
like Discord go to the chat side by themselves.

Built on HeadsetControl, which this package includes.")
# The libraries it links to are found by dpkg-shlibdeps; QML modules and tools it
# runs are listed here
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, \
qml6-module-qtquick-templates, qml6-module-qtquick-dialogs, qml6-module-qtquick-window, \
qml6-module-qtcore, qml6-module-org-kde-kirigami, \
qml6-module-org-kde-kirigamiaddons-settings, qml6-module-org-kde-kirigamiaddons-formcard, \
qml6-module-org-kde-kirigamiaddons-statefulapp, pulseaudio-utils")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "pipewire-pulse")
if(HEADROOM_BUNDLE_HEADSETCONTROL)
    # Both install /usr/bin/headsetcontrol and its udev rules
    set(CPACK_DEBIAN_PACKAGE_CONFLICTS "headsetcontrol")
    set(CPACK_DEBIAN_PACKAGE_REPLACES "headsetcontrol")
    set(CPACK_DEBIAN_PACKAGE_PROVIDES "headsetcontrol")
endif()
# New udev rules count once udev reloads them
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
    "${CMAKE_SOURCE_DIR}/packaging/debian/postinst;${CMAKE_SOURCE_DIR}/packaging/debian/postrm")
set(CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION ON)

if(HEADROOM_PACKAGE_DISTRO)
    set(CPACK_DEBIAN_FILE_NAME "headroom_${PROJECT_VERSION}_${HEADROOM_PACKAGE_DISTRO}_amd64.deb")
else()
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
endif()

# RPM (Fedora): libraries are found by rpm itself; QML modules and pactl listed here
set(CPACK_RPM_PACKAGE_LICENSE "GPL-3.0-only")
set(CPACK_RPM_PACKAGE_GROUP "Applications/Multimedia")
set(CPACK_RPM_PACKAGE_URL "https://github.com/Detsibli/Headroom")
set(CPACK_RPM_PACKAGE_DESCRIPTION "${CPACK_DEBIAN_PACKAGE_DESCRIPTION}")
set(CPACK_RPM_PACKAGE_AUTOREQ ON)
set(CPACK_RPM_PACKAGE_REQUIRES "qt6-qtdeclarative, kf6-kirigami, kf6-kirigami-addons, pulseaudio-utils")
set(CPACK_RPM_PACKAGE_RELEASE 1)
set(CPACK_RPM_PACKAGE_RELEASE_DIST ON)
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
if(HEADROOM_BUNDLE_HEADSETCONTROL)
    set(CPACK_RPM_PACKAGE_CONFLICTS "headsetcontrol")
    set(CPACK_RPM_PACKAGE_PROVIDES "headsetcontrol")
endif()
# Folders other packages own; systemd reloads udev rules by itself after installs
list(APPEND CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
    /usr/lib/udev /usr/lib/udev/rules.d /usr/share/knotifications6 /usr/share/metainfo
    /usr/share/locale /usr/share/icons/hicolor /usr/share/icons/hicolor/scalable
    /usr/share/icons/hicolor/scalable/apps /usr/share/icons/hicolor/scalable/status)

include(CPack)
