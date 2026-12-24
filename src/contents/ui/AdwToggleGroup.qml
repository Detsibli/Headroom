import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// libadwaita toggle group: a row of linked choices, one picked at a time.
// "model" is a list of { "label", "icon" }; "current" is the picked index.
Rectangle {
    id: group

    property var model: []
    property int current: 0
    signal picked(int index)

    implicitWidth: buttons.implicitWidth + 6
    implicitHeight: 34
    radius: 9
    color: Adw.fill(0.1)
    opacity: group.enabled ? 1 : 0.5

    RowLayout {
        id: buttons
        anchors.fill: parent
        anchors.margins: 3
        spacing: 3

        Repeater {
            model: group.model
            delegate: T.AbstractButton {
                id: toggle

                required property var modelData
                required property int index
                readonly property bool selected: index === group.current

                Layout.fillWidth: true
                Layout.fillHeight: true
                implicitWidth: label.implicitWidth + 24 + (icon.visible ? icon.width + 6 : 0)
                hoverEnabled: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: toggle.modelData.label
                Accessible.checked: toggle.selected

                background: Rectangle {
                    radius: 6
                    color: toggle.selected ? (Adw.dark ? Adw.fill(0.18) : "#ffffff") : (toggle.hovered ? Adw.fill(0.07) : "transparent")

                    Behavior on color {
                        ColorAnimation {
                            duration: Adw.fast
                        }
                    }

                    Rectangle {
                        visible: toggle.selected
                        z: -1
                        anchors.fill: parent
                        anchors.topMargin: 1
                        anchors.bottomMargin: -1
                        radius: parent.radius
                        color: Qt.rgba(0, 0, 0, Adw.dark ? 0.3 : 0.1)
                    }
                }

                contentItem: Item {
                    RowLayout {
                        anchors.centerIn: parent
                        spacing: 6

                        AdwIcon {
                            id: icon
                            visible: (toggle.modelData.icon ?? "") !== ""
                            source: toggle.modelData.icon ?? ""
                        }

                        AdwLabel {
                            id: label
                            text: toggle.modelData.label
                            wrapMode: Text.NoWrap
                            font.weight: toggle.selected ? Font.Bold : Font.Normal
                        }
                    }
                }

                onClicked: {
                    if (!toggle.selected)
                        group.picked(toggle.index);
                }
            }
        }
    }
}
