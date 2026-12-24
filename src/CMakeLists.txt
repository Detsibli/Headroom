qt_add_executable(headroom)

set_source_files_properties(../io.github.detsibli.Headroom.desktop PROPERTIES
    QT_RESOURCE_ALIAS headroom.desktop
)

qt_add_resources(headroom "resources"
    PREFIX "/resources"
    FILES
        ../io.github.detsibli.Headroom.desktop
)

# Notifications need their notifyrc. Running from the build folder, main.cpp
# points at this copy when none is installed.
configure_file(${CMAKE_SOURCE_DIR}/headroom.notifyrc ${CMAKE_BINARY_DIR}/share/knotifications6/headroom.notifyrc COPYONLY)
target_compile_definitions(headroom PRIVATE HEADROOM_BUILD_DATA_DIR="${CMAKE_BINARY_DIR}/share")

# Icons built into the app, so the window, the tray and the pages have them
# even when Headroom runs without being installed (see main.cpp)
file(GLOB HEADROOM_ICON_FILES ${CMAKE_SOURCE_DIR}/icons/sc-*-headroom*.svg)
set(HEADROOM_BUILTIN_ICONS)
foreach(icon ${HEADROOM_ICON_FILES})
    get_filename_component(icon_name ${icon} NAME)
    string(REGEX REPLACE "^sc-[a-z]+-" "" icon_alias ${icon_name})
    set_source_files_properties(${icon} PROPERTIES QT_RESOURCE_ALIAS ${icon_alias})
    list(APPEND HEADROOM_BUILTIN_ICONS ${icon})
endforeach()
qt_add_resources(headroom "icons"
    PREFIX "/icons"
    FILES
        ${HEADROOM_BUILTIN_ICONS}
)

ecm_add_qml_module(headroom
    URI io.github.headroom
    VERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    IMPORTS
        org.kde.kirigami
        org.kde.kirigamiaddons.settings
        org.kde.kirigamiaddons.formcard
)

# Adw.qml holds the theme (colors, fonts, sizes) as a singleton
set_source_files_properties(contents/ui/Adw.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

ecm_target_qml_sources(headroom
    SOURCES
        contents/ui/Main.qml
        contents/ui/DevicePage.qml
        contents/ui/HomePage.qml
        contents/ui/DeviceCard.qml
        contents/ui/DevicePicture.qml
        contents/ui/BatteryIndicator.qml
        contents/ui/UpdateBanners.qml
        contents/ui/WheelSection.qml
        contents/ui/LightingSection.qml
        contents/ui/VirtualSurroundSection.qml
        contents/ui/PreferencesDialog.qml
        contents/ui/AboutDialog.qml
        contents/ui/SettingsView.qml
        contents/ui/SetupPage.qml
        contents/ui/ChatAppsDialog.qml
        contents/ui/ProfilesSection.qml
        contents/ui/OsdWindow.qml
        contents/ui/Adw.qml
        contents/ui/AdwLabel.qml
        contents/ui/AdwIcon.qml
        contents/ui/AdwButton.qml
        contents/ui/AdwSwitch.qml
        contents/ui/AdwSlider.qml
        contents/ui/AdwLevelBar.qml
        contents/ui/AdwEntry.qml
        contents/ui/AdwGroup.qml
        contents/ui/AdwRow.qml
        contents/ui/AdwSwitchRow.qml
        contents/ui/AdwComboRow.qml
        contents/ui/AdwSpinRow.qml
        contents/ui/AdwEntryRow.qml
        contents/ui/AdwButtonRow.qml
        contents/ui/AdwMenu.qml
        contents/ui/AdwMenuItem.qml
        contents/ui/AdwMenuSeparator.qml
        contents/ui/AdwToggleGroup.qml
        contents/ui/AdwToasts.qml
        contents/ui/AdwBanner.qml
        contents/ui/AdwStatusPage.qml
        contents/ui/AdwHeaderBar.qml
        contents/ui/AdwWindowButtons.qml
        contents/ui/AdwScrollBar.qml
        contents/ui/AdwPage.qml
        contents/ui/AdwDialog.qml
)

target_sources(headroom PRIVATE
    main.cpp
    migration.h migration.cpp
    processqueue.h processqueue.cpp
    headsetcontrol.h headsetcontrol.cpp
    headsetkontrolconfig.h headsetkontrolconfig.cpp
    headsetkontrolnotifieritem.h headsetkontrolnotifieritem.cpp
    headsetcontroldevice.h headsetcontroldevice.cpp
    headsetcontroldevicebattery.h headsetcontroldevicebattery.cpp
    headsetkontrolapplication.h headsetkontrolapplication.cpp
    hrirgenerator.h hrirgenerator.cpp
    virtualsurround.h virtualsurround.cpp
    devicesurround.h devicesurround.cpp
    wheelinput.h wheelinput.cpp
    devicewheel.h devicewheel.cpp
    chatrouter.h chatrouter.cpp
    profilemanager.h profilemanager.cpp
    packageformat.h
    osd.h osd.cpp
)

kconfig_add_kcfg_files(headroom GENERATE_MOC headsetkontrolconfigbase.kcfgc)

# HeadsetControl, when Headroom builds and installs it (cmake/HeadsetControl.cmake)
if(HEADROOM_BUNDLE_HEADSETCONTROL)
    add_dependencies(headroom headsetcontrol_bundled)
    target_compile_definitions(headroom PRIVATE HEADROOM_BUNDLED_HEADSETCONTROL="${HEADROOM_BUNDLED_HEADSETCONTROL}")
endif()

target_link_libraries(headroom
    PRIVATE
        # Qt stuffs
        Qt6::Core
        Qt6::Gui
        Qt6::Quick
        Qt6::Qml
        Qt6::QuickControls2
        Qt6::Widgets
        Qt6::DBus
        Qt6::Network

        # KDE stuffs
        KF6::Kirigami
        KF6::I18n
        KF6::CoreAddons
        KF6::ConfigCore
        KF6::DBusAddons
        KF6::Notifications
        KF6::IconThemes
        KF6::StatusNotifierItem
        KF6::NotifyConfig
        KF6::Archive

        KirigamiAddonsStatefulApp
)

# Optional: places the Flatpak's own on-screen display on Wayland (see osd.cpp)
find_package(LayerShellQt CONFIG QUIET)
if(TARGET LayerShellQt::Interface)
    target_link_libraries(headroom PRIVATE LayerShellQt::Interface)
    target_compile_definitions(headroom PRIVATE HEADROOM_HAVE_LAYERSHELLQT)
endif()

install(TARGETS headroom ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
