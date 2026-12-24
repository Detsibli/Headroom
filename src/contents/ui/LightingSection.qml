import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs
import QtQuick.Templates as T

import io.github.headroom

// The headset's lights: on/off and color
AdwGroup {
    id: section

    property Device device: null

    readonly property bool hasLights: (section.device?.capabilities & (Device.Light | Device.LightColor)) ?? false
    readonly property bool hasColor: (section.device?.capabilities & Device.LightColor) ?? false
    readonly property color shownColor: section.device?.lightColor ?? "transparent"
    readonly property bool lightsOn: section.device?.light ?? false

    function hex(c) {
        return c.toString().toUpperCase();
    }

    title: i18nc("@title:group", "Lighting")
    visible: section.hasLights

    AdwSwitchRow {
        id: lightsRow
        title: i18nc("@option:check", "Lights")
        subtitle: section.lightsOn && section.hasColor ? section.hex(section.shownColor) : ""
        checked: section.lightsOn
        onToggled: {
            if (section.device)
                section.device.light = lightsRow.checked;
        }

        Connections {
            target: section.device
            function onLightChanged() {
                lightsRow.checked = section.device.light;
            }
        }
    }

    AdwRow {
        visible: section.hasColor
        topPadding: 14
        bottomPadding: 14

        prefix: Flow {
            Layout.fillWidth: true
            spacing: 12

            Repeater {
                model: [
                    { "name": i18nc("@item color", "Red"), "value": "#ff0000" },
                    { "name": i18nc("@item color", "Orange"), "value": "#ff6a00" },
                    { "name": i18nc("@item color", "Yellow"), "value": "#ffd800" },
                    { "name": i18nc("@item color", "Green"), "value": "#00ff00" },
                    { "name": i18nc("@item color", "Teal"), "value": "#00ffd5" },
                    { "name": i18nc("@item color", "Sky Blue"), "value": "#00b6ff" },
                    { "name": i18nc("@item color", "Blue"), "value": "#0026ff" },
                    { "name": i18nc("@item color", "Purple"), "value": "#8c00ff" },
                    { "name": i18nc("@item color", "Pink"), "value": "#ff00dc" },
                    { "name": i18nc("@item color", "White"), "value": "#ffffff" }
                ]

                delegate: T.AbstractButton {
                    id: swatch

                    required property var modelData
                    readonly property bool selected: Qt.colorEqual(section.shownColor, swatch.modelData.value)

                    implicitWidth: 36
                    implicitHeight: 36
                    hoverEnabled: true
                    Accessible.name: i18nc("@action:button set light color", "Set light color to %1", swatch.modelData.name)

                    background: Item {
                        // Accent ring around the chosen color
                        Rectangle {
                            anchors.fill: parent
                            radius: width / 2
                            color: "transparent"
                            border.width: 2
                            border.color: Adw.accentBg
                            visible: swatch.selected
                        }

                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: swatch.selected ? 4 : (swatch.hovered ? 1 : 2)
                            radius: width / 2
                            color: swatch.modelData.value
                            border.width: 1
                            border.color: Qt.rgba(0, 0, 0, 0.15)

                            Behavior on anchors.margins {
                                NumberAnimation {
                                    duration: Adw.fast
                                }
                            }
                        }
                    }

                    contentItem: Item {
                        AdwIcon {
                            anchors.centerIn: parent
                            visible: swatch.selected
                            source: "checkmark"
                            color: {
                                const c = Qt.lighter(swatch.modelData.value, 1);
                                return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b > 0.6 ? "black" : "white";
                            }
                        }
                    }

                    onClicked: {
                        if (section.device)
                            section.device.lightColor = swatch.modelData.value;
                    }
                }
            }
        }
    }

    AdwEntryRow {
        id: hexRow
        visible: section.hasColor
        title: i18nc("@label:textbox", "Hex Code")
        placeholderText: "#00B6FF"
        value: section.hex(section.shownColor)
        appliedText: section.hex(section.shownColor)
        validator: RegularExpressionValidator {
            regularExpression: /#?[0-9A-Fa-f]{6}/
        }
        onApplied: {
            if (section.device)
                section.device.lightColor = hexRow.value.startsWith("#") ? hexRow.value : "#" + hexRow.value;
        }

        Connections {
            target: section.device
            function onLightColorChanged() {
                hexRow.value = section.hex(section.device.lightColor);
            }
        }
    }

    AdwRow {
        visible: section.hasColor
        title: i18nc("@label", "Custom Color")
        activatable: true
        showArrow: true
        onClicked: colorDialog.open()

        Rectangle {
            implicitWidth: 24
            implicitHeight: 24
            radius: 12
            color: section.shownColor
            border.width: 1
            border.color: Qt.rgba(0, 0, 0, 0.15)
        }
    }

    Dialogs.ColorDialog {
        id: colorDialog
        title: i18nc("@title:window", "Light Color")
        selectedColor: section.shownColor
        onAccepted: {
            if (section.device)
                section.device.lightColor = colorDialog.selectedColor;
        }
    }
}
