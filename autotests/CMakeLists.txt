# Headroom's tests. Configure with -DBUILD_TESTING=ON, build, then run ctest.
#
# Each test runs on a private D-Bus session (dbus-run-session), in a private home,
# with fakes in place of the hardware and the system: fakes/fakeheadset.py as
# headsetcontrol, fakes/fakeaudio.py as pactl and systemctl. See testenv.h.

find_package(Qt6 ${QT6_MIN_VERSION} REQUIRED COMPONENTS Test)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)

# The app's code, built once more with the test hooks (HEADROOM_TESTING)
set(app ${CMAKE_SOURCE_DIR}/src)
add_library(headroom_testlib STATIC
    ${app}/migration.cpp
    ${app}/processqueue.cpp
    ${app}/headsetcontrol.cpp
    ${app}/headsetkontrolconfig.cpp
    ${app}/headsetkontrolnotifieritem.cpp
    ${app}/headsetcontroldevice.cpp
    ${app}/headsetcontroldevicebattery.cpp
    ${app}/headsetkontrolapplication.cpp
    ${app}/hrirgenerator.cpp
    ${app}/virtualsurround.cpp
    ${app}/devicesurround.cpp
    ${app}/wheelinput.cpp
    ${app}/devicewheel.cpp
    ${app}/chatrouter.cpp
    ${app}/profilemanager.cpp
    ${app}/osd.cpp
    testenv.cpp
)
kconfig_add_kcfg_files(headroom_testlib GENERATE_MOC ${app}/headsetkontrolconfigbase.kcfgc)

set_source_files_properties(${CMAKE_SOURCE_DIR}/io.github.detsibli.Headroom.desktop PROPERTIES QT_RESOURCE_ALIAS headroom.desktop)
qt_add_resources(headroom_testlib "test_resources"
    PREFIX "/resources"
    FILES ${CMAKE_SOURCE_DIR}/io.github.detsibli.Headroom.desktop
)

# The fakes, under the names Headroom runs
set(fakebin ${CMAKE_CURRENT_BINARY_DIR}/fakebin)
file(MAKE_DIRECTORY ${fakebin})
foreach(pair "headsetcontrol=fakeheadset.py" "pactl=fakeaudio.py" "systemctl=fakeaudio.py")
    string(REPLACE "=" ";" pair ${pair})
    list(GET pair 0 tool)
    list(GET pair 1 script)
    file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/fakes/${script} ${fakebin}/${tool} SYMBOLIC)
endforeach()

target_compile_definitions(headroom_testlib PUBLIC
    HEADROOM_TESTING
    HEADROOM_FAKEBIN_DIR="${fakebin}"
    HEADROOM_BUILD_SHARE_DIR="${CMAKE_BINARY_DIR}/share"
    HEADROOM_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    HEADROOM_TEST_QML_DIR="${CMAKE_CURRENT_BINARY_DIR}/qml"
)
target_include_directories(headroom_testlib PUBLIC
    ${app}
    ${CMAKE_BINARY_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(headroom_testlib PUBLIC
    Qt6::Core Qt6::Gui Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::Widgets Qt6::DBus Qt6::Network Qt6::Test
    KF6::Kirigami KF6::I18n KF6::CoreAddons KF6::ConfigCore KF6::DBusAddons KF6::Notifications
    KF6::IconThemes KF6::StatusNotifierItem KF6::NotifyConfig KF6::Archive
    KirigamiAddonsStatefulApp
)

# Headroom's QML files as a module the tests can load (for the on-screen display)
set(qmldir ${CMAKE_CURRENT_BINARY_DIR}/qml/io/github/headroom)
file(MAKE_DIRECTORY ${qmldir})
file(GLOB app_qml ${app}/contents/ui/*.qml)
set(qmldir_text "module io.github.headroom\n")
foreach(file ${app_qml})
    get_filename_component(name ${file} NAME_WE)
    get_filename_component(filename ${file} NAME)
    configure_file(${file} ${qmldir}/${filename} COPYONLY)
    if(name STREQUAL "Adw")
        string(APPEND qmldir_text "singleton ${name} 1.0 ${filename}\n")
    else()
        string(APPEND qmldir_text "${name} 1.0 ${filename}\n")
    endif()
endforeach()
file(WRITE ${qmldir}/qmldir ${qmldir_text})

function(headroom_add_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE headroom_testlib)
    # A private bus that can't start the desktop's own services (see dbus-session.conf)
    add_test(NAME ${name} COMMAND ${DBUS_RUN_SESSION} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/dbus-session.conf -- $<TARGET_FILE:${name}>)
    set_tests_properties(${name} PROPERTIES TIMEOUT 180)
endfunction()

headroom_add_test(test_hrirgenerator)
headroom_add_test(test_battery)
headroom_add_test(test_headsetcontrol)
headroom_add_test(test_surround)
headroom_add_test(test_wheel)
headroom_add_test(test_chatrouter)
headroom_add_test(test_profiles)
headroom_add_test(test_config)
headroom_add_test(test_migration)
headroom_add_test(test_processqueue)
headroom_add_test(test_osd)
headroom_add_test(test_tray)
headroom_add_test(test_wheelinput)

# The real program, end to end
headroom_add_test(test_app)
target_compile_definitions(test_app PRIVATE HEADROOM_APP_BINARY="$<TARGET_FILE:headroom>")
add_dependencies(test_app headroom)
set_tests_properties(test_app PROPERTIES TIMEOUT 600)

# The screenshots in screenshots/, taken the same way (not a test):
#   cmake --build build-tests --target screenshots
add_executable(headroom_screenshots screenshots.cpp)
target_link_libraries(headroom_screenshots PRIVATE headroom_testlib)
target_compile_definitions(headroom_screenshots PRIVATE HEADROOM_APP_BINARY="$<TARGET_FILE:headroom>")
add_dependencies(headroom_screenshots headroom)
add_custom_target(screenshots
    COMMAND ${DBUS_RUN_SESSION} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/dbus-session.conf -- $<TARGET_FILE:headroom_screenshots> ${CMAKE_SOURCE_DIR}/screenshots
    DEPENDS headroom_screenshots
    COMMENT "Taking screenshots into screenshots/"
    USES_TERMINAL)

# The files that ship, checked by the tools distributions and Flathub use
find_program(DESKTOP_FILE_VALIDATE desktop-file-validate)
if(DESKTOP_FILE_VALIDATE)
    add_test(NAME desktop_file COMMAND ${DESKTOP_FILE_VALIDATE} ${CMAKE_SOURCE_DIR}/io.github.detsibli.Headroom.desktop)
endif()
find_program(APPSTREAMCLI appstreamcli)
if(APPSTREAMCLI)
    add_test(NAME metainfo COMMAND ${APPSTREAMCLI} validate --no-net --explain ${CMAKE_SOURCE_DIR}/io.github.detsibli.Headroom.metainfo.xml)
endif()
find_program(UDEVADM udevadm)
if(UDEVADM)
    execute_process(COMMAND ${UDEVADM} verify --help RESULT_VARIABLE udevadm_verify OUTPUT_QUIET ERROR_QUIET)
    if(udevadm_verify EQUAL 0)
        add_test(NAME udev_rules COMMAND ${UDEVADM} verify --resolve-names=never ${CMAKE_SOURCE_DIR}/udev/70-headroom-wheel.rules)
    endif()
endif()
find_program(BASH bash)
foreach(script install-headroom.sh packaging/appimage/build-appimage.sh packaging/appimage/headroom-hook.sh
               packaging/debian/postinst packaging/debian/postrm tools/release.sh translation/merge.sh)
    string(MAKE_C_IDENTIFIER ${script} name)
    add_test(NAME script_${name} COMMAND ${BASH} -n ${CMAKE_SOURCE_DIR}/${script})
endforeach()
find_package(Git QUIET)
if(GIT_FOUND)
    add_test(NAME scripts_executable COMMAND ${BASH} ${CMAKE_CURRENT_SOURCE_DIR}/check-executable.sh ${CMAKE_SOURCE_DIR})
endif()
add_test(NAME install_script_distros COMMAND ${BASH} ${CMAKE_CURRENT_SOURCE_DIR}/check-install-script.sh ${CMAKE_SOURCE_DIR})
