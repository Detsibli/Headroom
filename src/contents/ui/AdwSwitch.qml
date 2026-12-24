import QtQuick
import QtQuick.Templates as T

// libadwaita switch: a pill that fills with the accent color when on
T.Switch {
    id: control

    implicitWidth: 46
    implicitHeight: 26
    hoverEnabled: true
    opacity: control.enabled ? 1 : 0.5

    indicator: Rectangle {
        width: control.width
        height: control.height
        radius: height / 2
        color: control.checked ? (control.hovered ? Qt.lighter(Adw.accentBg, 1.08) : Adw.accentBg) : Adw.fill(control.hovered ? 0.2 : 0.15)
        border.width: control.visualFocus ? 2 : 0
        border.color: Qt.alpha(Adw.accentBg, 0.5)

        Behavior on color {
            ColorAnimation {
                duration: Adw.fast
            }
        }

        Rectangle {
            id: knob
            width: 20
            height: 20
            radius: 10
            y: 3
            x: control.checked ? parent.width - width - 3 : 3
            color: "#ffffff"

            Behavior on x {
                NumberAnimation {
                    duration: Adw.fast
                    easing.type: Easing.OutCubic
                }
            }

            // Soft drop shadow
            Rectangle {
                z: -1
                anchors.fill: parent
                anchors.topMargin: 1
                anchors.bottomMargin: -1
                radius: parent.radius
                color: Qt.rgba(0, 0, 0, 0.2)
            }
        }
    }

    contentItem: Item {}
}
