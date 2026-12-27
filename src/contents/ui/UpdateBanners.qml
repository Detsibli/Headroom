import QtQuick
import QtQuick.Layouts

import io.github.headroom

// Under the header bar: a banner while updates are paused, and a thin bar
// counting down to the next check (when turned on in Preferences).
// A Column, not a ColumnLayout: a layout with nothing showing keeps its last
// height, which left a blank strip after the banner showed at start-up.
Column {
    Layout.fillWidth: true
    spacing: 0

    AdwBanner {
        width: parent.width
        visible: !HeadsetControl.isRunning
        text: i18nc("@info", "Headset updates are paused")
        buttonText: i18nc("@action:button", "Resume")
        onButtonClicked: HeadsetControl.start()
    }

    Rectangle {
        width: parent.width
        height: 2
        visible: Config.showCountdownProgress && HeadsetControl.countDownTime > 0
        color: "transparent"

        Rectangle {
            height: parent.height
            width: parent.width * Math.min(1, HeadsetControl.countDownTime / Math.max(1, Config.updateRate))
            color: Adw.accentBg
        }
    }
}
