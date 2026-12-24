import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import QtQuick.Templates as T

// libadwaita dialog: a floating sheet inside the window, with its own header
// bar and scrolling content
T.Popup {
    id: dialog

    property string title: ""
    property int preferredWidth: 560
    property int preferredHeight: 620
    property alias headerStart: header.start
    default property alias content: contentColumn.data

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(dialog.preferredWidth, parent.width - (parent.width < 440 ? 12 : 24))
    height: Math.min(dialog.preferredHeight, parent.height - 24)
    modal: true
    focus: true
    padding: 0
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside

    T.Overlay.modal: Rectangle {
        // Follows the window's rounded corners
        radius: dialog.parent && dialog.parent.Window.window && dialog.parent.Window.window.visibility === Window.Maximized ? 0 : Adw.windowRadius
        color: Qt.rgba(0, 0, 0.02, Adw.dark ? 0.4 : 0.2)
        Behavior on opacity {
            NumberAnimation {
                duration: Adw.fast
            }
        }
    }

    enter: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: Adw.fast
        }
        NumberAnimation {
            property: "scale"
            from: 0.95
            to: 1
            duration: Adw.slow
            easing.type: Easing.OutCubic
        }
    }
    exit: Transition {
        NumberAnimation {
            property: "opacity"
            to: 0
            duration: Adw.fast
        }
    }

    background: Rectangle {
        radius: Adw.windowRadius + 6
        color: Adw.dialogBg
        border.width: 1
        border.color: Adw.outline
    }

    contentItem: ColumnLayout {
        spacing: 0

        AdwHeaderBar {
            id: header
            title: dialog.title
            showWindowButtons: false
            color: "transparent"
            raised: flick.contentY > 0

            end: AdwButton {
                circular: true
                implicitWidth: 24
                implicitHeight: 24
                iconName: "window-close"
                Accessible.name: i18nc("@action:button", "Close")
                onClicked: dialog.close()
            }
        }

        Flickable {
            id: flick

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: contentColumn.implicitHeight + 36
            boundsBehavior: Flickable.StopAtBounds
            Controls.ScrollBar.vertical: AdwScrollBar {}

            ColumnLayout {
                id: contentColumn

                x: (flick.width - width) / 2
                y: 12
                // Less margin inside a narrow dialog
                width: Math.min(Adw.clampWidth, flick.width - 2 * (dialog.width < 440 ? 16 : 32))
                spacing: Adw.groupSpacing
            }
        }
    }
}
