import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

import io.github.headroom

// What the headset's volume wheel does: system volume, or a Game/Chat dial
ColumnLayout {
    id: section

    property Device device: null
    readonly property DeviceWheel wheel: section.device?.wheel ?? null
    readonly property bool gameChat: section.wheel?.mode === DeviceWheel.GameChat
    readonly property int inputState: section.wheel?.inputState ?? DeviceWheel.Active

    signal message(string text, bool error)

    Layout.fillWidth: true
    spacing: Adw.groupSpacing
    visible: !!section.device

    Connections {
        target: section.wheel
        function onErrorOccurred(error) {
            section.message(error, true);
        }
        function onInfoMessage(text) {
            section.message(text, false);
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "Volume Wheel")
        description: section.gameChat
            ? i18nc("@info", "Turn the wheel up for more game, down for more chat. In the middle both play at full volume.")
            : i18nc("@info", "The wheel changes the system volume. Switch to Game/Chat to make it balance game audio against voice chat.")

        AdwRow {
            title: i18nc("@label", "Wheel Controls")

            AdwToggleGroup {
                enabled: !(section.wheel?.busy ?? true)
                model: [
                    { "label": i18nc("@option wheel mode", "Volume"), "icon": "audio-volume-high" },
                    { "label": i18nc("@option wheel mode", "Game/Chat"), "icon": "audio-headset" }
                ]
                current: section.gameChat ? 1 : 0
                onPicked: index => {
                    if (section.wheel)
                        section.wheel.mode = index === 1 ? DeviceWheel.GameChat : DeviceWheel.Volume;
                }
            }
        }

        // The Game/Chat dial
        AdwRow {
            visible: section.gameChat
            implicitHeight: 92

            prefix: ColumnLayout {
                Layout.fillWidth: true
                spacing: 4

                RowLayout {
                    Layout.fillWidth: true

                    AdwLabel {
                        text: i18nc("@label slider end", "Chat %1%", section.wheel?.chatVolume ?? 100)
                        font.features: { "tnum": 1 }
                        wrapMode: Text.NoWrap
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    AdwButton {
                        flat: true
                        text: i18nc("@action:button", "Center")
                        visible: (section.wheel?.balance ?? 0) !== 0
                        onClicked: section.wheel.balance = 0
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    AdwLabel {
                        text: i18nc("@label slider end", "Game %1%", section.wheel?.gameVolume ?? 100)
                        font.features: { "tnum": 1 }
                        wrapMode: Text.NoWrap
                    }
                }

                AdwSlider {
                    id: balanceSlider
                    Layout.fillWidth: true
                    centerMark: true
                    fromCenter: true
                    from: -(section.wheel?.steps ?? 10)
                    to: section.wheel?.steps ?? 10
                    stepSize: 1
                    snapMode: T.Slider.SnapAlways
                    value: section.wheel?.balance ?? 0
                    Accessible.name: i18nc("@label:slider", "Game/Chat balance")
                    onMoved: {
                        if (section.wheel)
                            section.wheel.balance = balanceSlider.value;
                    }
                }
            }
        }

        AdwSwitchRow {
            visible: section.gameChat && (section.device?.surround.enabled ?? false)
            title: i18nc("@option:check", "Game Through Virtual Surround")
            subtitle: i18nc("@info", "Chat always plays straight to the headset")
            enabled: !(section.wheel?.busy ?? true)
            checked: section.wheel?.gameSurround ?? true
            onToggled: section.wheel.gameSurround = checked
        }

        AdwSwitchRow {
            visible: section.gameChat
            title: i18nc("@option:check", "Show Balance on Screen")
            subtitle: i18nc("@info", "While turning the wheel")
            checked: section.wheel?.showOsd ?? true
            onToggled: section.wheel.showOsd = checked
        }

        AdwSwitchRow {
            visible: section.gameChat
            title: i18nc("@option:check", "Send Chat Apps to Chat")
            subtitle: i18nc("@info", "Discord, TeamSpeak, Mumble, Zoom and others switch over on their own")
            checked: Config.autoRouteChat
            onToggled: Config.autoRouteChat = checked
        }

        AdwRow {
            visible: section.gameChat && Config.autoRouteChat
            title: i18nc("@action", "Chat Apps")
            subtitle: i18ncp("@info", "%1 app", "%1 apps", Config.chatApps.length)
            activatable: true
            showArrow: true
            onClicked: chatAppsDialog.open()
        }

        footer: [
            // Reading the wheel needs a one-time permission
            ColumnLayout {
                Layout.fillWidth: true
                visible: section.gameChat && section.inputState !== DeviceWheel.Active && !(Window.window?.screenshotMode ?? false)
                spacing: 6

                AdwLabel {
                    Layout.fillWidth: true
                    color: section.inputState === DeviceWheel.Searching ? Adw.dimFg : Adw.warningColor
                    text: {
                        switch (section.inputState) {
                        case DeviceWheel.Searching:
                            return i18nc("@info", "Waiting for the headset's wheel. Turn the headset on.");
                        case DeviceWheel.NoPermission:
                            return i18nc("@info", "Headroom isn't allowed to read the wheel yet. Run this once in a terminal (it asks for your password):");
                        case DeviceWheel.Busy:
                            return i18nc("@info", "Another program is holding the wheel. Close it and the wheel starts working here.");
                        default:
                            return "";
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: section.inputState === DeviceWheel.NoPermission
                    spacing: 6

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: command.implicitHeight + 16
                        radius: Adw.buttonRadius
                        color: Adw.fill(0.08)

                        TextEdit {
                            id: command
                            anchors.fill: parent
                            anchors.margins: 8
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextEdit.WrapAnywhere
                            color: Adw.windowFg
                            selectionColor: Adw.accentBg
                            font.family: "monospace"
                            font.pointSize: Adw.captionSize
                            text: section.wheel?.permissionCommand ?? ""
                        }
                    }

                    AdwButton {
                        iconName: "edit-copy"
                        Accessible.name: i18nc("@action:button", "Copy")
                        onClicked: {
                            command.selectAll();
                            command.copy();
                            command.deselect();
                            section.message(i18nc("@info", "Copied"), false);
                        }
                    }
                }
            },

            AdwLabel {
                Layout.fillWidth: true
                visible: section.gameChat
                dim: true
                style: "caption"
                text: Config.autoRouteChat
                    ? i18nc("@info", "Chat apps play through “%1” on their own. Everything else plays through “%2”, the default output.", section.wheel?.chatName ?? "", section.wheel?.gameName ?? "")
                    : i18nc("@info", "Set your voice chat app (Discord, TeamSpeak, Mumble…) to play through “%1”. Everything else plays through “%2”, the default output.", section.wheel?.chatName ?? "", section.wheel?.gameName ?? "")
            }
        ]
    }

    ChatAppsDialog {
        id: chatAppsDialog
    }
}
