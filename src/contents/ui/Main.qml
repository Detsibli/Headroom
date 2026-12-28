import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.statefulapp as StatefulApplication

import io.github.headroom

// The window draws its own title bar and rounded corners, as GNOME apps do
StatefulApplication.StatefulWindow {
    id: root

    objectName: "root"

    windowName: i18nc("@title:window", "Control your headset")
    title: "Headroom"

    flags: Qt.Window | Qt.FramelessWindowHint
    // Hidden until Component.onCompleted decides: showing it first and hiding it
    // straight after left the window on screen under X11, so "start hidden" failed
    visible: false
    color: "transparent"
    background: null

    width: 640
    height: 820
    minimumWidth: 360
    minimumHeight: 360

    pageStack.visible: false
    pageStack.globalToolBar.style: Kirigami.ApplicationHeaderStyle.None

    readonly property bool maximized: root.visibility === Window.Maximized || root.visibility === Window.FullScreen
    // The headset whose page is open; none on the home page
    readonly property Device selectedDevice: stack.currentItem?.device ?? null

    application: App {
        id: app

        configurationView: SettingsView {
            id: settingsView
            shortcutModel: app.shortcutsModel
            onPreferencesRequested: {
                root.restore();
                preferences.open();
            }
        }
    }

    function openDevice(device) {
        if (!device)
            return;
        if (root.selectedDevice === device)
            return;
        stack.pop(null, Controls.StackView.Immediate);
        stack.push(devicePageComponent, { "device": device });
    }

    function goHome() {
        stack.pop(null);
    }

    // Back to the home page when the open headset is unplugged
    Connections {
        target: HeadsetControl
        function onDevicesChanged() {
            if (stack.depth > 1 && HeadsetControl.devices.indexOf(root.selectedDevice) < 0)
                root.goHome();
        }
    }

    Component {
        id: homePageComponent

        HomePage {
            mainMenu: appMenu
            toasts: toastStack
            onDeviceOpened: device => root.openDevice(device)
        }
    }

    Component {
        id: setupPageComponent

        SetupPage {
            onFinished: stack.replace(null, homePageComponent)
        }
    }

    Component {
        id: devicePageComponent

        DevicePage {
            mainMenu: appMenu
            toasts: toastStack
        }
    }

    Rectangle {
        id: frame

        anchors.fill: parent
        z: 10
        radius: root.maximized ? 0 : Adw.windowRadius
        color: Adw.windowBg
        border.width: root.maximized ? 0 : 1
        border.color: Adw.outline

        Controls.StackView {
            id: stack

            anchors.fill: parent
            anchors.margins: frame.border.width
            clip: true

            // The one-time setup comes first, until it's finished or skipped
            initialItem: Config.setupDone ? homePageComponent : setupPageComponent

            // Pages slide in from the side, as in GNOME apps. The page underneath
            // fades, since pages are see-through over the window background.
            pushEnter: Transition {
                PropertyAnimation { property: "x"; from: stack.width; to: 0; duration: Adw.slow; easing.type: Easing.OutCubic }
                PropertyAnimation { property: "opacity"; from: 1; to: 1; duration: Adw.slow }
            }
            pushExit: Transition {
                PropertyAnimation { property: "x"; from: 0; to: -stack.width * 0.3; duration: Adw.slow; easing.type: Easing.OutCubic }
                PropertyAnimation { property: "opacity"; from: 1; to: 0; duration: Adw.slow }
            }
            popEnter: Transition {
                PropertyAnimation { property: "x"; from: -stack.width * 0.3; to: 0; duration: Adw.slow; easing.type: Easing.OutCubic }
                PropertyAnimation { property: "opacity"; from: 0; to: 1; duration: Adw.slow }
            }
            popExit: Transition {
                PropertyAnimation { property: "x"; from: 0; to: stack.width; duration: Adw.slow; easing.type: Easing.OutCubic }
                PropertyAnimation { property: "opacity"; from: 1; to: 0; duration: Adw.slow }
            }
            replaceEnter: pushEnter
            replaceExit: pushExit
        }

        AdwToasts {
            id: toastStack
        }
    }

    // Resizing from the edges and corners
    Repeater {
        model: [
            { "edges": Qt.LeftEdge, "cursor": Qt.SizeHorCursor },
            { "edges": Qt.RightEdge, "cursor": Qt.SizeHorCursor },
            { "edges": Qt.TopEdge, "cursor": Qt.SizeVerCursor },
            { "edges": Qt.BottomEdge, "cursor": Qt.SizeVerCursor },
            { "edges": Qt.TopEdge | Qt.LeftEdge, "cursor": Qt.SizeFDiagCursor },
            { "edges": Qt.BottomEdge | Qt.RightEdge, "cursor": Qt.SizeFDiagCursor },
            { "edges": Qt.TopEdge | Qt.RightEdge, "cursor": Qt.SizeBDiagCursor },
            { "edges": Qt.BottomEdge | Qt.LeftEdge, "cursor": Qt.SizeBDiagCursor }
        ]

        delegate: MouseArea {
            required property var modelData
            readonly property int band: 6
            readonly property int corner: 14
            readonly property bool onLeft: modelData.edges & Qt.LeftEdge
            readonly property bool onRight: modelData.edges & Qt.RightEdge
            readonly property bool onTop: modelData.edges & Qt.TopEdge
            readonly property bool onBottom: modelData.edges & Qt.BottomEdge
            readonly property bool isCorner: (onLeft || onRight) && (onTop || onBottom)

            parent: root.contentItem
            z: 20
            visible: !root.maximized
            x: onRight ? root.width - (isCorner ? corner : band) : 0
            y: onBottom ? root.height - (isCorner ? corner : band) : 0
            width: isCorner ? corner : (onLeft || onRight ? band : root.width)
            height: isCorner ? corner : (onTop || onBottom ? band : root.height)
            cursorShape: modelData.cursor
            acceptedButtons: Qt.LeftButton
            onPressed: root.startSystemResize(modelData.edges)
        }
    }

    AdwMenu {
        id: appMenu

        AdwMenuItem {
            text: i18nc("@action:inmenu", "Re-apply Settings to Headset")
            visible: !!root.selectedDevice
            onTriggered: root.selectedDevice.reApply()
        }
        AdwMenuItem {
            text: i18nc("@action:inmenu", "Use as Primary Headset")
            visible: !!root.selectedDevice && HeadsetControl.devices.length > 1
            checkable: true
            checked: root.selectedDevice?.setPrimaryAction.checked ?? false
            onTriggered: root.selectedDevice.setPrimaryAction.trigger()
        }
        AdwMenuItem {
            text: HeadsetControl.isRunning ? i18nc("@action:inmenu", "Pause Updates") : i18nc("@action:inmenu", "Resume Updates")
            onTriggered: HeadsetControl.isRunning ? HeadsetControl.stop() : HeadsetControl.start()
        }
        AdwMenuSeparator {}
        AdwMenuItem {
            text: i18nc("@action:inmenu", "Preferences")
            shortcutText: "Ctrl+,"
            onTriggered: preferences.open()
        }
        AdwMenuItem {
            text: i18nc("@action:inmenu", "About Headroom")
            onTriggered: about.open()
        }
        AdwMenuSeparator {}
        AdwMenuItem {
            text: i18nc("@action:inmenu", "Quit")
            shortcutText: "Ctrl+Q"
            onTriggered: app.action(App.Quit).trigger()
        }
    }

    PreferencesDialog {
        id: preferences
        app: app
        settingsView: settingsView
    }

    AboutDialog {
        id: about
    }

    Shortcut {
        sequences: [StandardKey.Preferences, "Ctrl+,"]
        onActivated: preferences.open()
    }
    Shortcut {
        sequences: [StandardKey.Quit, "Ctrl+Q"]
        onActivated: app.action(App.Quit).trigger()
    }
    Shortcut {
        sequences: [StandardKey.Refresh, "Ctrl+R"]
        onActivated: HeadsetControl.refresh()
    }
    Shortcut {
        sequences: [StandardKey.Back, "Escape"]
        enabled: stack.depth > 1 && !preferences.opened && !about.opened && !appMenu.opened
        onActivated: root.goHome()
    }
    Shortcut {
        sequence: "F10"
        onActivated: appMenu.popup(frame, frame.width - appMenu.width - 12, Adw.headerHeight)
    }

    onVisibleChanged: {
        if (visible)
            HeadsetControl.startCountDownUpdateTimer();
        else
            HeadsetControl.stopCountDownUpdateTimer();
    }

    Component.onCompleted: {
        // The one-time setup always shows, even when set to start hidden
        if (Config.runInBackground && Config.setupDone) {
            root.visible = !Config.startMinimized;
        } else {
            root.visible = true;
        }
    }

    Connections {
        target: app

        function onShowWindow() {
            root.restore();
        }

        function onShowDevice(device) {
            root.openDevice(device);
            root.restore();
        }
    }

    // Used by HEADROOM_SCREENSHOT (see main.cpp)
    // Set for screenshots (HEADROOM_SCREENSHOT): hides notices about the fake headset behind them
    property bool screenshotMode: false

    function screenshotSetup(scheme, show, scroll) {
        root.screenshotMode = true;
        Adw.scheme = scheme;
        // "setup:<step>" shows that step of the one-time setup
        if (show.startsWith("setup")) {
            if (!(stack.currentItem instanceof SetupPage))
                stack.replace(null, setupPageComponent, {}, Controls.StackView.Immediate);
            const step = show.split(":")[1] || "welcome";
            if (step === "finish")
                stack.currentItem.finish();
            else
                stack.currentItem.step = step;
            return;
        }
        if (show === "device" || show === "back")
            root.openDevice(HeadsetControl.devices[0]);
        if (show === "back")
            backTimer.start();
        // A page just opened has no height yet: scroll once it's laid out
        scrollShot.scroll = scroll;
        scrollShot.start();
        if (show === "preferences")
            preferences.open();
        else if (show === "about")
            about.open();
        else if (show === "chatapps")
            chatAppsShot.active = true;
        else if (show === "menu")
            appMenu.popup(frame, frame.width - appMenu.width - 12, Adw.headerHeight);
    }

    // For screenshots of the Chat Apps dialog, which otherwise opens from a headset's page
    Loader {
        id: chatAppsShot
        active: false
        sourceComponent: ChatAppsDialog {
            Component.onCompleted: open()
        }
    }

    Timer {
        id: scrollShot
        property int scroll: 0
        interval: 400
        onTriggered: stack.currentItem.scrollTo(scroll)
    }

    Timer {
        id: backTimer
        interval: 500
        onTriggered: stack.currentItem.goBack()
    }

    function restore() {
        root.show();
        root.raise();
        root.requestActivate();
    }
}
