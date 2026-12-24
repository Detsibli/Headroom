import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Minimize, maximize and close, drawn by the app as GNOME apps do
RowLayout {
    id: buttons

    spacing: 13

    component WindowButton: T.AbstractButton {
        id: button
        default property alias glyph: glyphArea.data
        implicitWidth: 24
        implicitHeight: 24
        hoverEnabled: true
        Accessible.name: button.text
        background: Rectangle {
            radius: 12
            color: button.down ? Adw.fill(0.3) : (button.hovered ? Adw.fill(0.15) : Adw.fill(0.1))
        }
        contentItem: Item {
            Item {
                id: glyphArea
                anchors.centerIn: parent
                width: 8
                height: 8
            }
        }
    }

    WindowButton {
        text: i18nc("@action:button window", "Minimize")
        onClicked: Window.window.showMinimized()

        Rectangle {
            y: parent.height - height
            width: parent.width
            height: 1.5
            color: Adw.windowFg
        }
    }

    WindowButton {
        id: maximizeButton
        readonly property bool maximized: Window.window && Window.window.visibility === Window.Maximized
        text: maximized ? i18nc("@action:button window", "Restore") : i18nc("@action:button window", "Maximize")
        onClicked: maximized ? Window.window.showNormal() : Window.window.showMaximized()

        Rectangle {
            visible: !maximizeButton.maximized
            anchors.fill: parent
            color: "transparent"
            border.width: 1.5
            border.color: Adw.windowFg
            radius: 1
        }
        Rectangle {
            visible: maximizeButton.maximized
            x: 2
            width: parent.width - 2
            height: parent.height - 2
            color: "transparent"
            border.width: 1.5
            border.color: Adw.windowFg
            radius: 1
        }
        Rectangle {
            visible: maximizeButton.maximized
            y: 2
            width: parent.width - 2
            height: parent.height - 2
            color: Adw.windowBg
            border.width: 1.5
            border.color: Adw.windowFg
            radius: 1
        }
    }

    WindowButton {
        text: i18nc("@action:button window", "Close")
        onClicked: Window.window.close()

        Repeater {
            model: [45, -45]
            Rectangle {
                required property int modelData
                anchors.centerIn: parent
                width: parent.width * 1.3
                height: 1.5
                rotation: modelData
                antialiasing: true
                color: Adw.windowFg
            }
        }
    }
}
