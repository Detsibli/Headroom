import QtQuick
import QtQuick.Templates as T

// libadwaita scale. "centerMark" draws a tick in the middle; "fromCenter"
// fills from the middle instead of from the start.
T.Slider {
    id: control

    property bool centerMark: false
    property bool fromCenter: false

    implicitWidth: 200
    implicitHeight: 30
    hoverEnabled: true
    opacity: control.enabled ? 1 : 0.5

    background: Item {
        x: control.leftPadding + 10
        width: control.availableWidth - 20
        height: control.availableHeight
        y: control.topPadding

        Rectangle {
            id: trough
            width: parent.width
            height: 4
            radius: 2
            anchors.verticalCenter: parent.verticalCenter
            color: Adw.fill(0.15)
        }

        Rectangle {
            readonly property real center: trough.width / 2
            readonly property real knobX: control.visualPosition * trough.width
            x: control.fromCenter ? Math.min(center, knobX) : 0
            width: control.fromCenter ? Math.abs(knobX - center) : knobX
            height: 4
            radius: 2
            anchors.verticalCenter: parent.verticalCenter
            color: Adw.accentBg
        }

        Rectangle {
            visible: control.centerMark
            x: trough.width / 2 - 1
            width: 2
            height: 12
            radius: 1
            anchors.verticalCenter: parent.verticalCenter
            color: Adw.fill(0.3)
        }
    }

    handle: Rectangle {
        x: control.leftPadding + 10 + control.visualPosition * (control.availableWidth - 20) - width / 2
        y: control.topPadding + (control.availableHeight - height) / 2
        width: 20
        height: 20
        radius: 10
        color: "#ffffff"
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? Qt.alpha(Adw.accentBg, 0.6) : Qt.rgba(0, 0, 0, 0.12)
        scale: control.pressed ? 1.1 : (control.hovered ? 1.05 : 1)

        Behavior on scale {
            NumberAnimation {
                duration: Adw.fast
            }
        }

        Rectangle {
            z: -1
            anchors.fill: parent
            anchors.topMargin: 1
            anchors.bottomMargin: -1
            radius: parent.radius
            color: Qt.rgba(0, 0, 0, 0.18)
        }
    }
}
