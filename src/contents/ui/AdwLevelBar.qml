import QtQuick
import QtQuick.Templates as T

// libadwaita level bar (thin rounded progress). Below "low" it turns orange,
// below "critical" red.
T.ProgressBar {
    id: control

    property real low: -1
    property real critical: -1

    implicitWidth: 120
    implicitHeight: 8

    background: Rectangle {
        implicitHeight: 8
        radius: height / 2
        color: Adw.fill(0.12)
    }

    contentItem: Item {
        Rectangle {
            width: control.visualPosition * parent.width
            height: parent.height
            radius: height / 2
            color: {
                if (control.critical >= 0 && control.value <= control.critical)
                    return Adw.destructiveBg;
                if (control.low >= 0 && control.value <= control.low)
                    return "#e5a50a";
                return Adw.accentBg;
            }

            Behavior on width {
                NumberAnimation {
                    duration: Adw.slow
                    easing.type: Easing.OutCubic
                }
            }
        }
    }
}
