import QtCore
import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs

import io.github.headroom

// Preferences, as a libadwaita preferences dialog
AdwDialog {
    id: dialog

    required property var app
    required property var settingsView

    title: i18nc("@title:window", "Preferences")

    AdwGroup {
        title: i18nc("@title:group", "Appearance")

        AdwRow {
            title: i18nc("@label", "Style")

            AdwToggleGroup {
                readonly property var schemes: ["system", "light", "dark"]
                model: [
                    { "label": i18nc("@option style", "System") },
                    { "label": i18nc("@option style", "Light") },
                    { "label": i18nc("@option style", "Dark") }
                ]
                current: Math.max(0, schemes.indexOf(Config.colorScheme))
                onPicked: index => Config.colorScheme = schemes[index]
            }
        }

        AdwRow {
            title: i18nc("@label", "Tray Icon")
            subtitle: Config.trayIconStyle === "monochrome" ? i18nc("@info", "Matches the panel's text color") : i18nc("@info", "Shows the battery in color")

            AdwToggleGroup {
                readonly property var styles: ["colored", "monochrome"]
                model: [
                    { "label": i18nc("@option tray icon", "Colored") },
                    { "label": i18nc("@option tray icon", "Monochrome") }
                ]
                current: Math.max(0, styles.indexOf(Config.trayIconStyle))
                onPicked: index => Config.trayIconStyle = styles[index]
            }
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "Background")

        AdwSwitchRow {
            title: i18nc("@option:check", "Keep Running in the Tray")
            subtitle: i18nc("@info", "Battery alerts and the Game/Chat wheel keep working with the window closed")
            checked: Config.runInBackground
            onToggled: Config.runInBackground = checked
        }

        AdwSwitchRow {
            title: i18nc("@option:check", "Start Hidden")
            subtitle: i18nc("@info", "Open to the tray instead of the window")
            enabled: Config.runInBackground
            checked: Config.startMinimized
            onToggled: Config.startMinimized = checked
        }

        AdwSwitchRow {
            title: i18nc("@option:check", "Start When You Log In")
            checked: Config.autoStart
            onToggled: Config.autoStart = checked
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "Battery Alerts")

        AdwSwitchRow {
            title: i18nc("@option:check", "Low Battery")
            subtitle: i18nc("@info", "Once when the battery drops to the level below, and again at 5%")
            checked: Config.lowBatteryAlert
            onToggled: Config.lowBatteryAlert = checked
        }

        AdwSpinRow {
            title: i18nc("@label:spinbox", "Alert At")
            enabled: Config.lowBatteryAlert
            from: 5
            to: 50
            stepSize: 5
            value: Config.lowBatteryLevel
            textFromValue: v => i18nc("@item percentage", "%1%", v)
            onValueModified: Config.lowBatteryLevel = value
        }

        AdwSwitchRow {
            title: i18nc("@option:check", "Fully Charged")
            subtitle: i18nc("@info", "When a charging headset reaches 100%")
            checked: Config.fullChargeAlert
            onToggled: Config.fullChargeAlert = checked
        }

        AdwSwitchRow {
            title: i18nc("@option:check", "Every 10%")
            subtitle: i18nc("@info", "A notification each time the battery level moves by 10%")
            checked: Config.regularBatteryUpdates
            onToggled: Config.regularBatteryUpdates = checked
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "Updates")

        AdwComboRow {
            id: rateRow

            readonly property var seconds: [0, 1, 2, 5, 10, 30, 60, 300]

            title: i18nc("@label:listbox", "Check the Headset Every")
            model: seconds.map(s => ({
                        "display": s === 0 ? i18nc("@item never check", "Never") : (s < 60 ? i18ncp("@item", "%1 second", "%1 seconds", s) : i18ncp("@item", "%1 minute", "%1 minutes", s / 60)),
                        "value": s
                    }))
            currentIndex: {
                const s = Math.round(Config.updateRate / 1000);
                const i = seconds.indexOf(s);
                return i >= 0 ? i : 3;
            }
            onActivated: index => Config.updateRate = seconds[index] * 1000
        }

        AdwSwitchRow {
            title: i18nc("@option:check", "Show Time Until Next Check")
            subtitle: i18nc("@info", "A thin bar under the header. Uses a little more CPU.")
            checked: Config.showCountdownProgress
            onToggled: Config.showCountdownProgress = checked
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "HeadsetControl")
        description: i18nc("@info", "The program Headroom uses to talk to headsets")

        AdwRow {
            title: i18nc("@label", "Program")
            subtitle: Config.executablePath || i18nc("@info", "Not found")
            subtitleSelectable: true

            AdwButton {
                text: i18nc("@action:button", "Choose…")
                onClicked: fileDialog.open()
            }
        }

        AdwRow {
            visible: HeadsetControl.version !== ""
            title: i18nc("@label", "Version")
            subtitle: HeadsetControl.version
        }

        AdwRow {
            visible: HeadsetControl.apiVersion !== ""
            title: i18nc("@label", "API Version")
            subtitle: HeadsetControl.apiVersion
        }

        AdwRow {
            visible: HeadsetControl.hidApiVersion !== ""
            title: i18nc("@label", "HIDAPI Version")
            subtitle: HeadsetControl.hidApiVersion
        }
    }

    AdwGroup {
        AdwRow {
            iconName: "preferences-desktop-notification"
            title: i18nc("@action", "Notifications")
            subtitle: i18nc("@info", "Sounds and popups for battery alerts, headset found and headset removed")
            activatable: true
            showArrow: true
            onClicked: dialog.app.action(App.ConfigureNotifications).trigger()
        }

        AdwRow {
            iconName: "preferences-desktop-keyboard-shortcut"
            title: i18nc("@action", "Keyboard Shortcuts")
            activatable: true
            showArrow: true
            onClicked: {
                dialog.close();
                dialog.settingsView.open("shortcuts");
            }
        }
    }

    Dialogs.FileDialog {
        id: fileDialog
        fileMode: Dialogs.FileDialog.OpenFile
        currentFolder: StandardPaths.standardLocations(StandardPaths.HomeLocation)[0]
        onAccepted: Config.setExecutablePathUrl(selectedFile)
    }
}
