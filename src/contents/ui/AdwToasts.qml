import QtQuick
import QtQuick.Layouts

// libadwaita toasts: short messages that rise from the bottom of the window
// and go away by themselves. Call show(text) or showError(text).
Item {
    id: overlay

    anchors.fill: parent
    z: 1000

    function show(text) {
        overlay.push(text, false);
    }
    function showError(text) {
        overlay.push(text, true);
    }
    function push(text, error) {
        if (!text)
            return;
        // The same message again just stays up longer
        if (toast.visible && message.text === text) {
            timer.restart();
            return;
        }
        message.text = text;
        toast.error = error;
        toast.shown = true;
        timer.interval = error ? 8000 : 4000;
        timer.restart();
    }

    Timer {
        id: timer
        onTriggered: toast.shown = false
    }

    Rectangle {
        id: toast

        property bool shown: false
        property bool error: false

        anchors.horizontalCenter: parent.horizontalCenter
        y: toast.shown ? parent.height - height - 18 : parent.height + 10
        visible: y < parent.height
        width: Math.min(row.implicitWidth + 24, parent.width - 24)
        height: Math.max(42, row.implicitHeight + 12)
        radius: height > 50 ? 18 : height / 2
        color: Adw.dark ? "#4a4a4f" : "#303034"

        Behavior on y {
            NumberAnimation {
                duration: Adw.slow
                easing.type: Easing.OutCubic
            }
        }

        RowLayout {
            id: row
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 6
            spacing: 6

            AdwIcon {
                visible: toast.error
                source: "dialog-warning"
                color: "#ffc252"
            }

            Text {
                id: message
                Layout.fillWidth: true
                Layout.maximumWidth: 480
                color: "#ffffff"
                font.family: Adw.fontFamily
                font.pointSize: Adw.bodySize
                wrapMode: Text.Wrap
            }

            AdwButton {
                flat: true
                circular: true
                implicitWidth: 30
                implicitHeight: 30
                iconName: "window-close"
                Accessible.name: i18nc("@action:button", "Dismiss")
                onClicked: toast.shown = false

                // Light icon on the dark toast
                contentItem: AdwIcon {
                    source: "window-close"
                    color: "#ffffff"
                }
            }
        }
    }
}
