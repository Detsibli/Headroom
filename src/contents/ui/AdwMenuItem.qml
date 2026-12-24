import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

T.MenuItem {
    id: item

    property string iconName: ""
    property string shortcutText: ""

    implicitWidth: Math.max(implicitBackgroundWidth, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: visible ? 34 : 0
    leftPadding: 12
    rightPadding: 12
    hoverEnabled: true
    opacity: item.enabled ? 1 : 0.5
    font.family: Adw.fontFamily
    font.pointSize: Adw.bodySize

    background: Rectangle {
        radius: Adw.buttonRadius
        color: item.down ? Adw.fill(0.14) : (item.highlighted || item.hovered ? Adw.fill(0.07) : "transparent")
    }

    contentItem: RowLayout {
        spacing: 10

        AdwIcon {
            visible: item.iconName !== ""
            source: item.iconName
        }

        Text {
            Layout.fillWidth: true
            text: item.text
            font: item.font
            color: Adw.windowFg
            elide: Text.ElideRight
        }

        AdwLabel {
            visible: item.shortcutText !== ""
            text: item.shortcutText
            dim: true
            wrapMode: Text.NoWrap
        }

        AdwIcon {
            visible: item.checkable
            opacity: item.checked ? 1 : 0
            source: "checkmark"
        }
    }
}
