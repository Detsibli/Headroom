import QtQuick
import QtQuick.Layouts

import io.github.headroom

// Saved headset setups, on the home page: click one to switch every headset to it
AdwGroup {
    id: section

    readonly property bool empty: Profiles.profiles.length === 0

    title: i18nc("@title:group", "Profiles")
    description: section.empty
        ? i18nc("@info", "Save how your headset is set up, and switch back in one click: here, from the tray, or with a keyboard shortcut.")
        : i18nc("@info", "Click one to switch to it.")

    headerSuffix: AdwButton {
        flat: true
        iconName: "list-add"
        text: i18nc("@action:button", "Save Current")
        onClicked: nameDialog.openFor("")
    }

    Repeater {
        model: Profiles.profiles

        delegate: AdwRow {
            id: profileRow

            required property var modelData

            iconName: modelData.iconName
            title: modelData.name
            subtitle: modelData.summary
            activatable: true
            onClicked: Profiles.apply(modelData.id)
            Accessible.description: modelData.active ? i18nc("@info", "Active") : modelData.summary

            // The active profile: a check in an accent-colored circle
            Rectangle {
                visible: profileRow.modelData.active
                implicitWidth: 22
                implicitHeight: 22
                radius: 11
                color: Adw.accentBg

                AdwIcon {
                    anchors.centerIn: parent
                    width: 14
                    height: 14
                    source: "checkmark"
                    color: Adw.accentFg
                }
            }

            AdwButton {
                id: moreButton
                flat: true
                circular: true
                iconName: "view-more-symbolic"
                Accessible.name: i18nc("@action:button", "More for %1", profileRow.modelData.name)
                onClicked: profileMenu.popup(moreButton, moreButton.width - profileMenu.width, moreButton.height + 4)
            }

            AdwMenu {
                id: profileMenu

                AdwMenuItem {
                    iconName: "document-save"
                    text: i18nc("@action:inmenu", "Save Current Setup Here")
                    onTriggered: Profiles.updateFromCurrent(profileRow.modelData.id)
                }
                AdwMenuItem {
                    iconName: "edit-rename"
                    text: i18nc("@action:inmenu", "Rename…")
                    onTriggered: nameDialog.openFor(profileRow.modelData.id, profileRow.modelData.name)
                }
                AdwMenuItem {
                    iconName: "edit-delete"
                    text: i18nc("@action:inmenu", "Delete")
                    onTriggered: Profiles.remove(profileRow.modelData.id)
                }
            }
        }
    }

    // With no profiles yet: two ready-made ones to start from
    AdwRow {
        visible: section.empty
        iconName: "input-gaming"
        title: i18nc("@item profile name", "Gaming")
        subtitle: i18nc("@info profile summary", "Game/Chat wheel · Lights on")

        AdwButton {
            text: i18nc("@action:button", "Add")
            onClicked: Profiles.addPreset("gaming")
        }
    }

    AdwRow {
        visible: section.empty
        iconName: "call-start"
        title: i18nc("@item profile name", "Calls")
        subtitle: i18nc("@info profile summary", "Volume wheel · Lights off")

        AdwButton {
            text: i18nc("@action:button", "Add")
            onClicked: Profiles.addPreset("calls")
        }
    }

    // Naming a new profile, or renaming one
    AdwDialog {
        id: nameDialog

        property string profileId: ""

        function openFor(id, name) {
            nameDialog.profileId = id;
            nameRow.value = name ?? "";
            nameRow.appliedText = "";
            nameDialog.open();
            nameRow.forceActiveFocus();
        }

        title: nameDialog.profileId === "" ? i18nc("@title:window", "Save Profile") : i18nc("@title:window", "Rename Profile")
        preferredWidth: 440
        preferredHeight: 300

        AdwGroup {
            description: nameDialog.profileId === "" ? i18nc("@info", "Saves what the wheel does, the lights, virtual surround and sidetone, as they are now.") : ""

            AdwEntryRow {
                id: nameRow
                title: i18nc("@label:textbox", "Name")
                placeholderText: i18nc("@info:placeholder", "Like “Movies”")
                applyText: nameDialog.profileId === "" ? i18nc("@action:button", "Save") : i18nc("@action:button", "Rename")
                onApplied: {
                    if (nameDialog.profileId === "")
                        Profiles.saveCurrent(nameRow.value);
                    else
                        Profiles.rename(nameDialog.profileId, nameRow.value);
                    nameDialog.close();
                }
            }
        }
    }
}
