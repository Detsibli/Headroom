import QtQuick
import QtQuick.Layouts

import io.github.headroom

// The first page: every connected headset as a card. A card opens that
// headset's page.
AdwPage {
    id: page

    required property var mainMenu
    required property var toasts

    signal deviceOpened(Device device)

    // The primary headset first, then the rest as HeadsetControl lists them
    readonly property var devices: {
        const all = HeadsetControl.devices.slice();
        const primary = Config.primary;
        if (primary.length < 2)
            return all;
        const index = all.findIndex(d => d.vendorId === primary[0] && d.productId === primary[1]);
        if (index > 0)
            all.unshift(all.splice(index, 1)[0]);
        return all;
    }

    title: "Headroom"

    headerStart: AdwButton {
        flat: true
        iconName: "view-refresh"
        Accessible.name: i18nc("@action:button", "Refresh")
        onClicked: HeadsetControl.refresh()
    }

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
        visible: page.devices.length === 0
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

    ColumnLayout {
        Layout.fillWidth: true
        visible: page.devices.length > 0
        spacing: 14

        ColumnLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: 2
            spacing: 2

            AdwLabel {
                Layout.fillWidth: true
                text: i18nc("@title", "Your Headsets")
                style: "title-2"
            }
            AdwLabel {
                Layout.fillWidth: true
                text: i18ncp("@info", "%1 connected", "%1 connected", page.devices.length)
                dim: true
            }
        }

        Repeater {
            model: page.devices

            delegate: DeviceCard {
                required property Device modelData
                Layout.fillWidth: true
                device: modelData
                primary: page.devices.length > 1 && modelData === page.devices[0] && Config.primary.length >= 2
                onClicked: page.deviceOpened(modelData)
            }
        }

        AdwLabel {
            Layout.fillWidth: true
            Layout.topMargin: 4
            horizontalAlignment: Text.AlignHCenter
            text: i18nc("@info", "Pick a headset to change its wheel, lights and sound.")
            style: "caption"
            dim: true
        }
    }

    ProfilesSection {
        Layout.fillWidth: true
        visible: page.devices.length > 0
    }
}
