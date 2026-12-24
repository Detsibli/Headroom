import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

import io.github.headroom

// Shown once, on Headroom's first start: finds the headset, picks what its
// wheel does, and sets the look and how Headroom runs. Everything here can be
// changed later in Preferences or on the headset's page.
AdwPage {
    id: page

    signal finished

    readonly property var devices: HeadsetControl.devices ? HeadsetControl.devices.slice() : []
    // The headset the wheel step sets up: the primary one, or else the first.
    // Not called "device", which Main reads as the open headset page.
    readonly property Device headset: {
        const primary = Config.primary;
        if (primary.length >= 2) {
            const match = page.devices.find(d => d.vendorId === primary[0] && d.productId === primary[1]);
            if (match)
                return match;
        }
        return page.devices.length > 0 ? page.devices[0] : null;
    }
    readonly property bool gameChat: page.headset?.wheel?.mode === DeviceWheel.GameChat

    // The wheel step only makes sense with a headset
    readonly property var steps: page.headset ? ["welcome", "headset", "wheel", "look", "done"] : ["welcome", "headset", "look", "done"]
    property string step: "welcome"
    readonly property int stepIndex: Math.max(0, page.steps.indexOf(page.step))

    function next() {
        if (page.stepIndex < page.steps.length - 1)
            page.step = page.steps[page.stepIndex + 1];
        else
            page.finish();
    }

    function back() {
        if (page.stepIndex > 0)
            page.step = page.steps[page.stepIndex - 1];
    }

    function finish() {
        Config.setupDone = true;
        page.finished();
    }

    title: ""

    headerEnd: AdwButton {
        visible: page.step !== "done"
        flat: true
        text: i18nc("@action:button skip the setup", "Skip")
        onClicked: page.finish()
    }

    // A big choice with an icon, for the wheel step
    component Choice: T.AbstractButton {
        id: choice

        property string iconName
        property string description
        property bool selected: false

        implicitWidth: choiceLayout.implicitWidth + leftPadding + rightPadding
        implicitHeight: choiceLayout.implicitHeight + topPadding + bottomPadding
        padding: 16
        hoverEnabled: true

        Accessible.role: Accessible.RadioButton
        Accessible.checked: choice.selected

        background: Rectangle {
            radius: Adw.cardRadius
            color: choice.selected ? Qt.alpha(Adw.accentBg, 0.12) : (choice.down ? Adw.fill(0.08) : (choice.hovered ? Adw.fill(0.04) : Adw.cardBg))
            border.width: choice.selected ? 2 : 1
            border.color: choice.selected ? Adw.accentBg : Adw.cardShade

            Behavior on color {
                ColorAnimation {
                    duration: Adw.fast
                }
            }
        }

        contentItem: Item {}

        RowLayout {
            id: choiceLayout

            x: choice.leftPadding
            y: choice.topPadding
            width: choice.width - choice.leftPadding - choice.rightPadding
            spacing: 14

            Kirigami.Icon {
                Layout.alignment: Qt.AlignTop
                implicitWidth: 32
                implicitHeight: 32
                source: choice.iconName
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4

                AdwLabel {
                    Layout.fillWidth: true
                    text: choice.text
                    style: "heading"
                }
                AdwLabel {
                    Layout.fillWidth: true
                    text: choice.description
                    dim: true
                }
            }

            // Selected: a check in an accent-colored circle
            Rectangle {
                Layout.alignment: Qt.AlignVCenter
                implicitWidth: 22
                implicitHeight: 22
                radius: 11
                color: choice.selected ? Adw.accentBg : "transparent"
                border.width: choice.selected ? 0 : 2
                border.color: Adw.fill(0.25)

                AdwIcon {
                    anchors.centerIn: parent
                    width: 14
                    height: 14
                    visible: choice.selected
                    source: "checkmark"
                    color: Adw.accentFg
                }
            }
        }
    }

    // A centered heading for each step
    component StepTitle: ColumnLayout {
        property alias iconName: stepIcon.source
        property alias title: stepTitleLabel.text
        property alias description: stepDescription.text

        Layout.fillWidth: true
        spacing: 8

        Kirigami.Icon {
            id: stepIcon
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: 8
            implicitWidth: 64
            implicitHeight: 64
            visible: source !== ""
        }
        AdwLabel {
            id: stepTitleLabel
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            style: "title-1"
        }
        AdwLabel {
            id: stepDescription
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            dim: true
            visible: text !== ""
        }
    }

    // Welcome
    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: 24
        visible: page.step === "welcome"
        spacing: 8

        Kirigami.Icon {
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: 16
            implicitWidth: 128
            implicitHeight: 128
            source: "headroom"
            fallback: "audio-headset"
        }
        AdwLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: i18nc("@title", "Welcome to Headroom")
            style: "title-1"
        }
        AdwLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: i18nc("@info", "Battery, lights, surround sound and a Game/Chat wheel for your headset. A few quick choices and you're set.")
            dim: true
        }
        AdwButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 24
            pill: true
            suggested: true
            text: i18nc("@action:button", "Get Started")
            onClicked: page.next()
        }
    }

    // The headset
    ColumnLayout {
        Layout.fillWidth: true
        visible: page.step === "headset"
        spacing: 24

        StepTitle {
            iconName: page.devices.length > 0 ? "" : "audio-headset"
            title: page.devices.length > 0
                ? i18ncp("@title", "Found Your Headset", "Found Your Headsets", page.devices.length)
                : i18nc("@title", "Connect Your Headset")
            description: {
                if (!Config.executablePath)
                    return i18nc("@info", "HeadsetControl, the program Headroom uses to talk to headsets, isn't installed. Install Headroom with its build, or choose the program in Preferences.");
                if (page.devices.length > 0)
                    return i18nc("@info", "Headroom can see it. Settings for each headset are on its own page.");
                return i18nc("@info", "Plug in the headset or its wireless receiver and switch the headset on. You can also do this later.");
            }
        }

        Repeater {
            model: page.devices

            delegate: RowLayout {
                id: found

                required property Device modelData

                Layout.fillWidth: true
                spacing: 16

                DevicePicture {
                    device: found.modelData
                    size: 56
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    AdwLabel {
                        Layout.fillWidth: true
                        text: found.modelData.product || found.modelData.device
                        style: "title-4"
                        elide: Text.ElideRight
                        wrapMode: Text.NoWrap
                    }
                    BatteryIndicator {
                        device: found.modelData
                        barWidth: 100
                    }
                }
            }
        }

        AdwButton {
            Layout.alignment: Qt.AlignHCenter
            visible: page.devices.length === 0 && !!Config.executablePath
            pill: true
            text: i18nc("@action:button", "Look Again")
            onClicked: HeadsetControl.refresh()
        }
    }

    // The wheel
    ColumnLayout {
        Layout.fillWidth: true
        visible: page.step === "wheel"
        spacing: 12

        StepTitle {
            Layout.bottomMargin: 12
            title: i18nc("@title", "What Should the Wheel Do?")
            description: i18nc("@info", "The volume wheel on %1", page.headset ? (page.headset.product || page.headset.device) : "")
        }

        Choice {
            Layout.fillWidth: true
            iconName: "audio-volume-high"
            text: i18nc("@option wheel mode", "Volume")
            description: i18nc("@info", "Turns the volume of everything up and down, as usual.")
            selected: !page.gameChat
            enabled: !(page.headset?.wheel?.busy ?? true)
            onClicked: page.headset.wheel.mode = DeviceWheel.Volume
        }

        Choice {
            Layout.fillWidth: true
            iconName: "audio-headset"
            text: i18nc("@option wheel mode", "Game/Chat")
            description: i18nc("@info", "Balances game audio against voice chat. Up for more game, down for more chat, and both at full volume in the middle.")
            selected: page.gameChat
            enabled: !(page.headset?.wheel?.busy ?? true)
            onClicked: page.headset.wheel.mode = DeviceWheel.GameChat
        }

        AdwLabel {
            Layout.fillWidth: true
            Layout.topMargin: 4
            visible: page.gameChat
            text: i18nc("@info", "Discord, TeamSpeak, Mumble, Zoom and other chat apps play through “%1” on their own. Everything else plays through “%2”.", page.headset?.wheel?.chatName ?? "", page.headset?.wheel?.gameName ?? "")
            style: "caption"
            dim: true
        }
    }

    // Look and running in the background
    ColumnLayout {
        Layout.fillWidth: true
        visible: page.step === "look"
        spacing: Adw.groupSpacing

        StepTitle {
            title: i18nc("@title", "Make It Yours")
            description: i18nc("@info", "How Headroom looks, and how it runs")
        }

        AdwGroup {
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
            AdwSwitchRow {
                title: i18nc("@option:check", "Keep Running in the Tray")
                subtitle: i18nc("@info", "Battery alerts and the Game/Chat wheel keep working with the window closed")
                checked: Config.runInBackground
                onToggled: Config.runInBackground = checked
            }

            AdwSwitchRow {
                title: i18nc("@option:check", "Start When You Log In")
                checked: Config.autoStart
                onToggled: Config.autoStart = checked
            }
        }
    }

    // Done
    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: 24
        visible: page.step === "done"
        spacing: 8

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: 16
            implicitWidth: 96
            implicitHeight: 96
            radius: width / 2
            color: Qt.alpha(Adw.successColor, 0.16)

            AdwIcon {
                anchors.centerIn: parent
                width: 48
                height: 48
                source: "checkmark"
                color: Adw.successColor
            }
        }
        AdwLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: i18nc("@title", "You're All Set")
            style: "title-1"
        }
        AdwLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: i18nc("@info", "Change any of this later in Preferences, or on your headset's page.")
            dim: true
        }
        AdwButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 24
            pill: true
            suggested: true
            text: i18nc("@action:button", "Start Using Headroom")
            onClicked: page.finish()
        }
    }

    // Back, where you are, and Next
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 8
        visible: page.step !== "welcome" && page.step !== "done"
        spacing: 12

        AdwButton {
            Layout.preferredWidth: nextButton.implicitWidth
            text: i18nc("@action:button", "Back")
            onClicked: page.back()
        }

        Item {
            Layout.fillWidth: true
            implicitHeight: dots.implicitHeight

            Row {
                id: dots
                anchors.centerIn: parent
                spacing: 8

                Repeater {
                    model: page.steps.length

                    delegate: Rectangle {
                        required property int index
                        width: 8
                        height: 8
                        radius: 4
                        color: index === page.stepIndex ? Adw.accentBg : Adw.fill(0.2)
                    }
                }
            }
        }

        AdwButton {
            id: nextButton
            suggested: true
            text: i18nc("@action:button", "Next")
            onClicked: page.next()
        }
    }
}
