import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// libadwaita button row: a whole row that acts as a button, label centered
T.AbstractButton {
    id: row

    readonly property bool isAdwRow: true
    property bool showSeparator: false
    property string iconName: ""
    property bool suggested: false
    property bool destructive: false

    readonly property color fg: row.suggested ? Adw.accentColor : (row.destructive ? Adw.destructiveColor : Adw.windowFg)

    width: parent ? parent.width : implicitWidth
    implicitHeight: Adw.rowHeight
    hoverEnabled: true
    opacity: row.enabled ? 1 : 0.5
    font.family: Adw.fontFamily
    font.pointSize: Adw.bodySize
    font.weight: Font.Bold

    background: Rectangle {
        color: row.down ? Adw.fill(0.1) : (row.hovered ? Adw.fill(0.04) : "transparent")

        Rectangle {
            visible: row.showSeparator
            width: parent.width
            height: 1
            color: Adw.separator
        }
    }

    contentItem: Item {
        RowLayout {
            anchors.centerIn: parent
            spacing: 6

            AdwIcon {
                visible: row.iconName !== ""
                source: row.iconName
                color: row.fg
            }

            Text {
                text: row.text
                font: row.font
                color: row.fg
            }
        }
    }
}
