import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import QtQuick.Dialogs as Dialogs
import QtCore

import io.github.headroom

// One headset's status and settings, opened from the home page
AdwPage {
    id: page

    property Device device: null
    required property var mainMenu
    required property var toasts

    readonly property int caps: page.device?.capabilities ?? 0
    readonly property string deviceName: page.device ? (page.device.product || page.device.device) : ""

    function showMessage(text, error) {
        error ? page.toasts.showError(text) : page.toasts.show(text);
    }

    // The name shows in the header once the big one has scrolled away
    title: page.scrollY > 170 ? page.deviceName : ""

    headerEnd: AdwButton {
        id: menuButton
        flat: true
        iconName: "application-menu"
        Accessible.name: i18nc("@action:button", "Main Menu")
        onClicked: page.mainMenu.popup(menuButton, menuButton.width - page.mainMenu.width, menuButton.height + 6)
    }

    banners: UpdateBanners {}

    Connections {
        target: HeadsetControl
        function onParsingErrorOccurred(error) {
            page.toasts.showError(error);
        }
        function onProcessErrorOccurred(error) {
            page.toasts.showError(error);
        }
    }

    // No headset
    AdwStatusPage {
        Layout.fillWidth: true
        Layout.topMargin: 48
        visible: !page.device
        iconName: "audio-headset"
        title: i18nc("@title", "No Headset Found")
        description: i18nc("@info", "Connect a supported headset or its wireless receiver, and turn the headset on.")

        AdwButton {
            pill: true
            suggested: true
            text: i18nc("@action:button", "Look Again")
            onClicked: HeadsetControl.refresh()
        }
    }

    // Hero: the headset, its name and battery
    ColumnLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: 6
        visible: !!page.device
        spacing: 6

        // The picture; clicking it picks another one
        T.AbstractButton {
            id: pictureButton

            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: 12
            implicitWidth: heroPicture.implicitWidth
            implicitHeight: heroPicture.implicitHeight
            hoverEnabled: true
            Accessible.name: i18nc("@action:button", "Change Picture")
            onClicked: pictureMenu.popup(pictureButton, (pictureButton.width - pictureMenu.width) / 2, pictureButton.height)

            contentItem: DevicePicture {
                id: heroPicture
                device: page.device
                size: 112
            }

            // Edit badge, as on GNOME's avatar pickers
            Rectangle {
                x: parent.width / 2 + 112 / 2 * 0.71 - width / 2
                y: parent.height / 2 + 112 / 2 * 0.71 - height / 2
                width: 32
                height: 32
                radius: 16
                color: pictureButton.down ? Qt.darker(Adw.popoverBg, 1.1) : Adw.popoverBg
                border.width: 1
                border.color: Adw.cardShade
                opacity: pictureButton.hovered || pictureButton.visualFocus || pictureMenu.opened ? 1 : 0.85

                AdwIcon {
                    anchors.centerIn: parent
                    source: "document-edit"
                }
            }

            AdwMenu {
                id: pictureMenu

                AdwMenuItem {
                    text: i18nc("@action:inmenu picture", "Headset")
                    checkable: true
                    checked: page.device?.picture === "audio-headset"
                    onTriggered: page.device.setPictureIcon("audio-headset")
                }
                AdwMenuItem {
                    text: i18nc("@action:inmenu picture", "Headphones")
                    checkable: true
                    checked: page.device?.picture === "audio-headphones"
                    onTriggered: page.device.setPictureIcon("audio-headphones")
                }
                AdwMenuItem {
                    text: i18nc("@action:inmenu picture", "Speakers")
                    checkable: true
                    checked: page.device?.picture === "audio-speakers"
                    onTriggered: page.device.setPictureIcon("audio-speakers")
                }
                AdwMenuSeparator {}
                AdwMenuItem {
                    text: i18nc("@action:inmenu", "Choose Picture…")
                    onTriggered: pictureDialog.open()
                }
                AdwMenuItem {
                    visible: page.device?.hasCustomPicture ?? false
                    text: i18nc("@action:inmenu", "Remove Picture")
                    onTriggered: page.device.setPictureIcon("audio-headset")
                }
            }

            Dialogs.FileDialog {
                id: pictureDialog
                title: i18nc("@title:window", "Choose a Picture for %1", page.deviceName)
                nameFilters: [i18nc("@item:inlistbox file type", "Pictures (*.png *.jpg *.jpeg *.svg *.webp *.gif *.bmp)")]
                currentFolder: StandardPaths.writableLocation(StandardPaths.PicturesLocation)
                onAccepted: {
                    const error = page.device.setPictureFile(pictureDialog.selectedFile);
                    if (error)
                        page.toasts.showError(error);
                }
            }
        }

        AdwLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: page.deviceName
            style: "title-1"
        }

        AdwLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            visible: !!page.device && page.device.device !== page.deviceName
            text: page.device?.device ?? ""
            dim: true
        }

        BatteryIndicator {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 6
            device: page.device
        }

        AdwLabel {
            Layout.fillWidth: true
            visible: text !== ""
            horizontalAlignment: Text.AlignHCenter
            text: page.device?.battery?.timeLeftText ?? ""
            style: "caption"
            dim: true
        }
    }

    WheelSection {
        device: page.device
        visible: !!page.device
        onMessage: (text, error) => page.showMessage(text, error)
    }

    // Hardware Game/Chat dial on headsets that have one (SteelSeries and others)
    AdwGroup {
        title: i18nc("@title:group", "Chat-Mix")
        visible: !!page.device && (page.caps & Device.ChatMix) !== 0

        AdwRow {
            title: i18nc("@label", "Chat-Mix Level")

            AdwLevelBar {
                Layout.preferredWidth: 160
                from: 0
                to: 128
                value: page.device?.chatMix ?? 0
            }

            AdwLabel {
                Layout.minimumWidth: 30
                text: page.device?.chatMix ?? ""
                dim: true
                horizontalAlignment: Text.AlignRight
            }
        }
    }

    AdwGroup {
        id: soundGroup
        title: i18nc("@title:group", "Sound")
        visible: !!page.device && (page.caps & (Device.VoicePrompt | Device.Sidetone | Device.InactiveTime | Device.NotificationSound)) !== 0

        AdwSwitchRow {
            id: voicePromptRow
            visible: (page.caps & Device.VoicePrompt) !== 0
            title: i18nc("@option:check", "Voice Prompts")
            subtitle: i18nc("@info", "Spoken messages from the headset, like “Battery low”")
            checked: page.device?.voicePrompt ?? true
            onToggled: page.device.voicePrompt = voicePromptRow.checked
        }

        // Sidetone: off, or on at a level that's kept while it's off
        AdwSwitchRow {
            id: sidetoneRow
            visible: (page.caps & Device.Sidetone) !== 0
            title: i18nc("@option:check", "Sidetone")
            subtitle: i18nc("@info", "Hear your own voice through the headset, so you don't talk too loud")
            checked: (page.device?.sidetone ?? 0) > 0
            onToggled: page.device.setSidetoneOn(sidetoneRow.checked)
        }

        AdwRow {
            visible: sidetoneRow.visible && sidetoneRow.checked
            title: i18nc("@label:slider", "How Loud")

            AdwSlider {
                id: sidetoneSlider
                Layout.preferredWidth: 180
                from: 1
                to: 128
                stepSize: 1
                value: page.device?.sidetone ?? 64
                Accessible.name: i18nc("@label:slider", "Sidetone level")
                onMoved: page.device.sidetone = sidetoneSlider.value
            }

            AdwLabel {
                Layout.minimumWidth: 44
                horizontalAlignment: Text.AlignRight
                // HeadsetControl's 1-128, shown as a percentage
                text: i18nc("@item percentage", "%1%", Math.max(1, Math.round(sidetoneSlider.value / 128 * 100)))
                font.features: { "tnum": 1 }
                wrapMode: Text.NoWrap
                dim: true
            }
        }

        AdwSpinRow {
            visible: (page.caps & Device.InactiveTime) !== 0
            title: i18nc("@label:spinbox", "Turn Off When Idle")
            subtitle: i18nc("@info", "0 keeps it on")
            from: 0
            to: 90
            stepSize: 5
            value: page.device?.inactiveTime ?? 0
            textFromValue: v => v === 0 ? i18nc("@item never turn off", "Never") : i18ncp("@item:valuesuffix", "%1 minute", "%1 minutes", v)
            onValueModified: page.device.inactiveTime = value
        }

        AdwEntryRow {
            id: notificationRow
            visible: (page.caps & Device.NotificationSound) !== 0
            title: i18nc("@label:textbox", "Notification Sound")
            placeholderText: i18nc("@info:placeholder", "Sound number")
            applyText: i18nc("@action:button", "Play")
            appliedText: ""
            onApplied: {
                page.device.playNotification(notificationRow.value);
                notificationRow.appliedText = "";
            }
        }
    }

    LightingSection {
        device: page.device
        visible: !!page.device && hasLights
    }

    VirtualSurroundSection {
        device: page.device
        visible: !!page.device
        onMessage: (text, error) => page.showMessage(text, error)
    }

    AdwGroup {
        title: i18nc("@title:group", "Equalizer")
        visible: !!page.device && (page.caps & (Device.Equalizer | Device.EqualizerPreset)) !== 0

        AdwComboRow {
            visible: (page.caps & Device.EqualizerPreset) !== 0
            title: i18nc("@label:listbox", "Preset")
            model: [
                { "display": i18nc("@item:inlistbox", "Default"), "value": 0 },
                { "display": i18nc("@item:inlistbox", "Preset %1", 1), "value": 1 },
                { "display": i18nc("@item:inlistbox", "Preset %1", 2), "value": 2 },
                { "display": i18nc("@item:inlistbox", "Preset %1", 3), "value": 3 }
            ]
            currentIndex: page.device?.equalizerPreset ?? 0
            onActivated: index => page.device.equalizerPreset = index
        }

        AdwEntryRow {
            id: equalizerRow
            visible: (page.caps & Device.Equalizer) !== 0
            title: i18nc("@label:textbox", "Curve")
            placeholderText: i18nc("@info:placeholder", "Values, separated by spaces")
            value: page.device?.equalizer ?? ""
            appliedText: page.device?.equalizer ?? ""
            onApplied: page.device.equalizer = equalizerRow.value
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "Microphone")
        visible: !!page.device && (page.caps & (Device.MicrophoneMuteLedBrightness | Device.MicrophoneVolume)) !== 0

        AdwRow {
            visible: (page.caps & Device.MicrophoneVolume) !== 0
            title: i18nc("@label:slider", "Volume")

            AdwSlider {
                id: micVolumeSlider
                Layout.preferredWidth: 180
                from: 0
                to: 128
                stepSize: 1
                value: page.device?.microphoneVolume ?? 0
                Accessible.name: i18nc("@label:slider", "Microphone volume")
                onMoved: page.device.microphoneVolume = micVolumeSlider.value
            }
        }

        AdwRow {
            visible: (page.caps & Device.MicrophoneMuteLedBrightness) !== 0
            title: i18nc("@label:slider", "Mute Light Brightness")

            AdwSlider {
                id: micLightSlider
                Layout.preferredWidth: 180
                from: 0
                to: 3
                stepSize: 1
                snapMode: T.Slider.SnapAlways
                value: page.device?.microphoneBrightness ?? 3
                Accessible.name: i18nc("@label:slider", "Microphone mute light brightness")
                onMoved: page.device.microphoneBrightness = micLightSlider.value
            }
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "Device Details")
        visible: !!page.device

        AdwRow {
            title: i18nc("@label", "Model")
            subtitle: page.device?.device ?? ""
            subtitleSelectable: true
        }
        AdwRow {
            title: i18nc("@label", "Vendor")
            subtitle: page.device?.vendor ?? ""
            subtitleSelectable: true
            visible: subtitle !== ""
        }
        AdwRow {
            title: i18nc("@label", "USB IDs")
            subtitle: page.device ? `${page.device.vendorId}:${page.device.productId}` : ""
            subtitleSelectable: true
        }
    }
}
