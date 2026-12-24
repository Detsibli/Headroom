cmake_minimum_required(VERSION 3.20)

# Project info
project(Headroom VERSION 1.0.0 LANGUAGES CXX)

set(QT6_MIN_VERSION "6.5.0")
set(KF6_MIN_VERSION "6.0.0")
set(KIRIGAMI_ADDONS_MIN_VERSION "1.3.0")

# Tests are off unless asked for (-DBUILD_TESTING=ON): packages don't need them.
# KDECMakeSettings would turn them on otherwise.
option(BUILD_TESTING "Build the tests (see autotests/)" OFF)

# Standard KDE project config
find_package(ECM 6.0.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMSetupVersion)
include(ECMFindQmlModule)
include(ECMQmlModule)
include(ECMPoQmTools)
include(ECMInstallIcons)

ecm_setup_version(${PROJECT_VERSION}
    VARIABLE_PREFIX HEADROOM
    VERSION_HEADER "${CMAKE_CURRENT_BINARY_DIR}/src/headroomversion.h"
)

find_package(Qt6 ${QT6_MIN_VERSION} REQUIRED COMPONENTS
    Core
    Gui
    Quick
    Qml
    QuickControls2
    Widgets
    DBus
    Network
)

find_package(KF6 ${KF6_MIN_VERSION} REQUIRED COMPONENTS
    Kirigami
    I18n
    CoreAddons
    Config
    DBusAddons
    Notifications
    IconThemes
    StatusNotifierItem
    NotifyConfig
    Archive
)

find_package(KF6 1.3.0 REQUIRED COMPONENTS KirigamiAddons)

qt_policy(SET QTP0001 NEW)

ecm_find_qmlmodule(org.kde.kirigami ${KF6_MIN_VERSION})
ecm_find_qmlmodule(org.kde.kirigamiaddons.settings ${KIRIGAMI_ADDONS_MIN_VERSION})
ecm_find_qmlmodule(org.kde.kirigamiaddons.formcard ${KIRIGAMI_ADDONS_MIN_VERSION})
ecm_find_qmlmodule(org.kde.kirigamiaddons.statefulapp ${KIRIGAMI_ADDONS_MIN_VERSION})

# Subdir to sources
include(cmake/HeadsetControl.cmake)

add_subdirectory(src)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()

## Source formating
include(KDEClangFormat)
file(GLOB_RECURSE ALL_CLANG_FORMAT_SOURCE_FILES *.cpp *.h *.hpp *.c)
kde_clang_format(${ALL_CLANG_FORMAT_SOURCE_FILES})

include(KDEGitCommitHooks)
kde_configure_git_pre_commit_hook(CHECKS CLANG_FORMAT)

include(FeatureSummary)
feature_summary(WHAT ALL INCLUDE_QUIET_PACKAGES FATAL_ON_MISSING_REQUIRED_PACKAGES)

# Build translation
add_subdirectory(translation)

# Install rules
install(PROGRAMS io.github.detsibli.Headroom.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES io.github.detsibli.Headroom.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})
install(FILES headroom.notifyrc DESTINATION ${KDE_INSTALL_KNOTIFYRCDIR})

file(GLOB ICON_FILES ${CMAKE_SOURCE_DIR}/icons/*.svg)
ecm_install_icons(ICONS ${ICON_FILES} DESTINATION ${KDE_INSTALL_ICONDIR})

# Packages: "cpack -G DEB" in the build folder (see cmake/Packaging.cmake)
include(cmake/Packaging.cmake)
