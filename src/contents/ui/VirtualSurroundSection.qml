import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs

import io.github.headroom

// Virtual 7.1 surround for one headset, and its sound profile
ColumnLayout {
    id: section

    property Device device: null
    readonly property DeviceSurround surround: section.device?.surround ?? null

    signal message(string text, bool error)

    Layout.fillWidth: true
    spacing: Adw.groupSpacing
    visible: !!section.device

    Connections {
        target: VirtualSurround
        function onErrorOccurred(error) {
            section.message(error, true);
        }
        function onInfoMessage(text) {
            section.message(text, false);
        }
    }

    Connections {
        target: section.surround
        function onErrorOccurred(error) {
            section.message(error, true);
        }
        function onInfoMessage(text) {
            section.message(text, false);
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "Virtual Surround")
        description: i18nc("@info", "Turns 5.1 and 7.1 game and movie audio into 3D sound on this headset, like DTS Headphone:X or Dolby Atmos for Headphones.")

        AdwSwitchRow {
            id: enabledRow
            title: i18nc("@option:check", "Virtual 7.1 Surround")
            subtitle: i18nc("@info", "Adds the output “%1”", section.surround?.surroundName ?? "")
            enabled: !VirtualSurround.busy
            checked: section.surround?.enabled ?? false
            onToggled: {
                if (section.surround && section.surround.enabled !== enabledRow.checked)
                    section.surround.setEnabled(enabledRow.checked);
            }

            Connections {
                target: section.surround
                function onEnabledChanged() {
                    enabledRow.checked = section.surround.enabled;
                }
            }
        }

        AdwSwitchRow {
            id: makeDefaultRow
            title: i18nc("@option:check", "Make It the Default Output")
            subtitle: i18nc("@info", "Otherwise pick it per game or app in your sound settings")
            checked: section.surround?.makeDefault ?? true
            onToggled: section.surround.makeDefault = makeDefaultRow.checked

            Connections {
                target: section.surround
                function onMakeDefaultChanged() {
                    makeDefaultRow.checked = section.surround.makeDefault;
                }
            }
        }

        AdwComboRow {
            id: outputRow

            function sync() {
                outputRow.currentIndex = Math.max(0, outputRow.indexOfValue(section.surround?.outputDevice ?? ""));
            }

            title: i18nc("@label:listbox", "Play Through")
            subtitle: {
                const s = section.surround;
                if (!s || s.outputDevice)
                    return "";
                return s.detectedOutputName ? i18nc("@info", "Found: %1", s.detectedOutputName) : i18nc("@info", "This headset's output wasn't found. Turn it on, or choose one.");
            }
            enabled: !VirtualSurround.busy
            model: VirtualSurround.outputDevices
            Component.onCompleted: sync()
            onModelChanged: sync()
            onActivated: section.surround.outputDevice = outputRow.currentValue

            Connections {
                target: section.surround
                function onOutputDeviceChanged() {
                    outputRow.sync();
                }
            }
            Connections {
                target: section
                function onSurroundChanged() {
                    outputRow.sync();
                }
            }
        }

        footer: AdwLabel {
            Layout.fillWidth: true
            dim: true
            style: "caption"
            text: i18nc("@info", "Set games to 7.1 or 5.1 audio to use every position. Stereo still plays, from the front left and right.")
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "Sound Profile")
        description: i18nc("@info", "How sound from each speaker reaches your ears. Different profiles suit different people, so try a few.")

        AdwComboRow {
            id: profileRow

            function sync() {
                profileRow.currentIndex = Math.max(0, profileRow.indexOfValue(section.surround?.profile ?? ""));
            }

            title: i18nc("@label:listbox", "Profile")
            enabled: !VirtualSurround.busy
            model: VirtualSurround.profiles
            Component.onCompleted: sync()
            onModelChanged: sync()
            onActivated: section.surround.profile = profileRow.currentValue

            Connections {
                target: section.surround
                function onProfileChanged() {
                    profileRow.sync();
                }
            }
            Connections {
                target: section
                function onSurroundChanged() {
                    profileRow.sync();
                }
            }
        }

        // HeSuVi download progress
        AdwRow {
            visible: VirtualSurround.downloading
            title: VirtualSurround.downloadStatus

            AdwLevelBar {
                Layout.preferredWidth: 120
                from: 0
                to: 1
                value: VirtualSurround.downloadProgress
            }

            AdwButton {
                flat: true
                circular: true
                iconName: "dialog-cancel"
                Accessible.name: i18nc("@action:button", "Cancel")
                onClicked: VirtualSurround.cancelDownload()
            }
        }

        AdwRow {
            visible: !VirtualSurround.downloading
            iconName: VirtualSurround.downloadError ? "dialog-warning" : "download"
            title: {
                if (VirtualSurround.downloadError)
                    return i18nc("@action", "Try Downloading HeSuVi Profiles Again");
                if (VirtualSurround.hesuviProfileCount > 0)
                    return i18nc("@action", "Download HeSuVi Profiles Again");
                return i18nc("@action", "Download HeSuVi Profiles");
            }
            subtitle: {
                if (VirtualSurround.downloadError)
                    return VirtualSurround.downloadError;
                if (VirtualSurround.hesuviProfileCount > 0)
                    return i18ncp("@info", "%1 profile installed, including DTS Headphone:X, Dolby Atmos and Windows Sonic", "%1 profiles installed, including DTS Headphone:X, Dolby Atmos and Windows Sonic", VirtualSurround.hesuviProfileCount);
                return i18nc("@info", "About 36 profiles such as DTS Headphone:X, Dolby Atmos and Windows Sonic (27 MB from SourceForge)");
            }
            activatable: true
            onClicked: VirtualSurround.downloadHesuvi()
        }

        AdwRow {
            iconName: "document-import"
            title: i18nc("@action", "Import HRIR Profile…")
            subtitle: i18nc("@info", "A 14-channel .wav file in HeSuVi format")
            activatable: true
            showArrow: true
            onClicked: importDialog.open()
        }

        AdwRow {
            iconName: "folder-open"
            title: i18nc("@action", "Open Profiles Folder")
            activatable: true
            showArrow: true
            onClicked: VirtualSurround.openProfilesFolder()
        }
    }

    Dialogs.FileDialog {
        id: importDialog

        title: i18nc("@title:window", "Import HRIR Profile")
        nameFilters: [i18nc("@item:inlistbox file type", "WAV files (*.wav *.WAV)")]
        onAccepted: {
            const path = VirtualSurround.importProfile(importDialog.selectedFile);
            if (path && section.surround)
                section.surround.profile = path;
        }
    }
}
