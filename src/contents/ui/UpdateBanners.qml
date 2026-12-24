import QtQuick
import QtQuick.Layouts

import io.github.headroom

// Under the header bar: a banner while updates are paused, and a thin bar
// counting down to the next check (when turned on in Preferences)
ColumnLayout {
    Layout.fillWidth: true
    spacing: 0

    AdwBanner {
        Layout.fillWidth: true
        visible: !HeadsetControl.isRunning
        text: i18nc("@info", "Headset updates are paused")
        buttonText: i18nc("@action:button", "Resume")
        onButtonClicked: HeadsetControl.start()
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 2
        visible: Config.showCountdownProgress && HeadsetControl.countDownTime > 0
        color: "transparent"

        Rectangle {
            height: parent.height
            width: parent.width * Math.min(1, HeadsetControl.countDownTime / Math.max(1, Config.updateRate))
            color: Adw.accentBg
        }
    }
}
