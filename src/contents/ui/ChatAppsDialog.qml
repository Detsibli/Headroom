import QtQuick
import QtQuick.Layouts

import io.github.headroom

// Which apps count as voice chat, and go to a headset's Chat output on their own
AdwDialog {
    id: dialog

    title: i18nc("@title:window", "Chat Apps")
    preferredWidth: 520
    preferredHeight: 640

    onOpened: ChatRouter.refresh()

    AdwGroup {
        title: i18nc("@title:group", "Playing Now")
        description: i18nc("@info", "Turn an app on to send it to Chat. Headroom remembers it for next time.")

        Repeater {
            model: ChatRouter.streams

            delegate: AdwSwitchRow {
                required property var modelData
                iconName: modelData.iconName || "audio-volume-high"
                title: modelData.name
                subtitle: modelData.inChat ? i18nc("@info", "Playing in Chat") : i18nc("@info", "Playing in Game or elsewhere")
                checked: modelData.chat
                onToggled: ChatRouter.setAppIsChat(modelData.key, checked)
            }
        }

        AdwRow {
            visible: ChatRouter.streams.length === 0
            title: i18nc("@info", "No apps are playing sound")
            subtitle: i18nc("@info", "Start a call, and the app shows up here")
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "Always Sent to Chat")
        description: i18nc("@info", "Matched against each app's program name, so “discord” also catches Discord from Flatpak")

        Repeater {
            model: Config.chatApps

            delegate: AdwRow {
                required property string modelData
                title: modelData

                AdwButton {
                    flat: true
                    circular: true
                    iconName: "list-remove"
                    Accessible.name: i18nc("@action:button", "Remove %1", modelData)
                    onClicked: ChatRouter.removeApp(modelData)
                }
            }
        }

        AdwEntryRow {
            id: addRow
            title: i18nc("@label", "Add an App")
            placeholderText: i18nc("@info:placeholder", "Program name")
            applyText: i18nc("@action:button", "Add")
            onApplied: {
                ChatRouter.addApp(addRow.value);
                addRow.value = "";
                addRow.appliedText = "";
            }
        }
    }

    AdwGroup {
        AdwButtonRow {
            text: i18nc("@action:button", "Restore the Default List")
            onClicked: ChatRouter.resetApps()
        }
    }
}
