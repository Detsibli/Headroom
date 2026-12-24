import QtQuick
import org.kde.kirigami as Kirigami

// A one-color ("symbolic") icon, tinted like text
Kirigami.Icon {
    property bool dim: false

    implicitWidth: 16
    implicitHeight: 16
    isMask: true
    color: dim ? Adw.dimFg : Adw.windowFg
}
