import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

import io.github.headroom

// A headset on the home page: its picture, name, battery and what's turned on.
// Clicking it opens the headset's page.
T.AbstractButton {
    id: card

    required property Device device
    property bool primary: false

    readonly property int caps: card.device?.capabilities ?? 0
    readonly property string deviceName: card.device ? (card.device.product || card.device.device) : ""
    readonly property bool lightsOn: card.device?.light ?? false
    readonly property bool hasLightColor: (card.caps & Device.LightColor) !== 0
    readonly property bool gameChat: card.device?.wheel?.mode === DeviceWheel.GameChat
    readonly property bool surroundOn: card.device?.surround?.enabled ?? false
    // A narrow window gets a smaller picture and tighter spacing
    readonly property bool compact: card.width < 420

    implicitWidth: layout.implicitWidth + leftPadding + rightPadding
    implicitHeight: layout.implicitHeight + topPadding + bottomPadding
    padding: card.compact ? 14 : 20
    hoverEnabled: true

    Accessible.name: card.deviceName

    background: Rectangle {
        radius: Adw.cardRadius
        color: Adw.cardBg
        border.width: 1
        border.color: Adw.cardShade

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: card.down ? Adw.fill(0.08) : (card.hovered ? Adw.fill(0.03) : "transparent")

            Behavior on color {
                ColorAnimation {
                    duration: Adw.fast
                }
            }
        }

        // Keyboard focus ring
        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            radius: parent.radius + 3
            color: "transparent"
            border.width: 2
            border.color: Qt.alpha(Adw.accentBg, 0.5)
            visible: card.visualFocus
        }
    }

    component Chip: Rectangle {
        property alias text: chipLabel.text
        property color dot: "transparent"

        implicitWidth: chipRow.implicitWidth + 20
        implicitHeight: 26
        radius: height / 2
        color: Adw.fill(0.07)

        RowLayout {
            id: chipRow
            anchors.centerIn: parent
            spacing: 6

            Rectangle {
                visible: parent.parent.dot.a > 0
                implicitWidth: 10
                implicitHeight: 10
                radius: 5
                color: parent.parent.dot
                border.width: 1
                border.color: Adw.cardShade
            }

            AdwLabel {
                id: chipLabel
                style: "caption"
                font.weight: Font.DemiBold
                wrapMode: Text.NoWrap
            }
        }
    }

    contentItem: Item {}

    ColumnLayout {
        id: layout

        x: card.leftPadding
        y: card.topPadding
        width: card.width - card.leftPadding - card.rightPadding
        spacing: card.compact ? 12 : 16

        RowLayout {
            Layout.fillWidth: true
            spacing: card.compact ? 12 : 18

            DevicePicture {
                device: card.device
                size: card.compact ? 52 : 70
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 4

                AdwLabel {
                    Layout.fillWidth: true
                    text: card.deviceName
                    style: "title-4"
                    elide: Text.ElideRight
                    wrapMode: Text.NoWrap
                }

                AdwLabel {
                    Layout.fillWidth: true
                    visible: !!card.device && card.device.device !== card.deviceName
                    text: card.device?.device ?? ""
                    style: "caption"
                    dim: true
                    elide: Text.ElideRight
                    wrapMode: Text.NoWrap
                }

                BatteryIndicator {
                    Layout.topMargin: 4
                    Layout.fillWidth: true
                    Layout.maximumWidth: implicitWidth
                    device: card.device
                    barWidth: 100
                }

                AdwLabel {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: card.device?.battery?.timeLeftText ?? ""
                    style: "caption"
                    dim: true
                    elide: Text.ElideRight
                    wrapMode: Text.NoWrap
                }
            }

            AdwIcon {
                Layout.alignment: Qt.AlignVCenter
                source: "go-next"
                dim: true
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: 8

            Chip {
                visible: card.primary
                text: i18nc("@info:status", "Primary")
                color: Qt.alpha(Adw.accentBg, 0.18)
            }
            Chip {
                text: card.gameChat ? i18nc("@info:status", "Game/Chat Wheel") : i18nc("@info:status", "Volume Wheel")
            }
            Chip {
                visible: card.surroundOn
                text: i18nc("@info:status", "Virtual Surround")
            }
            Chip {
                visible: (card.caps & (Device.Light | Device.LightColor)) !== 0
                text: card.lightsOn ? i18nc("@info:status", "Lights On") : i18nc("@info:status", "Lights Off")
                dot: card.lightsOn && card.hasLightColor ? (card.device?.lightColor ?? "transparent") : "transparent"
            }
            Chip {
                visible: ((card.caps & Device.ChatMix) !== 0)
                text: i18nc("@info:status", "Chat-Mix %1", card.device?.chatMix ?? 0)
            }
        }
    }
}
