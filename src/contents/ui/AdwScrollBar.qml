import QtQuick
import QtQuick.Templates as T

// Thin overlay scroll bar that widens on hover
T.ScrollBar {
    id: control

    implicitWidth: 14
    padding: 3
    minimumSize: 0.1
    visible: control.size < 1
    opacity: control.active || control.hovered ? 1 : 0.0
    hoverEnabled: true

    Behavior on opacity {
        NumberAnimation {
            duration: Adw.slow
        }
    }

    contentItem: Rectangle {
        implicitWidth: control.hovered || control.pressed ? 8 : 3
        radius: width / 2
        color: Adw.fill(control.pressed ? 0.5 : 0.3)
        x: control.width - width - 3

        Behavior on implicitWidth {
            NumberAnimation {
                duration: Adw.fast
            }
        }
    }
}
