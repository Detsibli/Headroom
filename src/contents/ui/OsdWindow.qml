import QtQuick
import QtQuick.Layouts
import QtQuick.Window

// Headroom's own on-screen display, for when Plasma's can't be reached (a Flatpak):
// the Game/Chat balance or a profile name, at the bottom of the screen for a moment.
// osd.cpp places it (layer-shell on Wayland) and calls show().
Window {
    id: osd

    property string iconName: ""
    property string text: ""
    // 0-100 for a bar, -1 for none
    property int percent: -1

    function show(iconName: string, text: string, percent: int) {
        osd.iconName = iconName;
        osd.text = text;
        osd.percent = percent;
        osd.visible = true;
        hideTimer.restart();
    }

    width: 340
    height: osd.percent >= 0 ? 84 : 60
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus | Qt.WindowTransparentForInput | Qt.Tool
    title: "Headroom OSD"

    Timer {
        id: hideTimer
        interval: 1500
        onTriggered: osd.visible = false
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: 6
        radius: Adw.cardRadius + 6
        color: Adw.popoverBg
        border.color: Adw.outline
        border.width: 1

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: 18
            anchors.rightMargin: 18
            spacing: 8

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: osd.percent >= 0 ? 12 : 0
                Layout.fillHeight: osd.percent < 0
                spacing: 10

                AdwIcon {
                    implicitWidth: 20
                    implicitHeight: 20
                    source: osd.iconName
                }

                AdwLabel {
                    text: osd.text
                    font.pointSize: Adw.title4Size
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
            }

            Rectangle {
                visible: osd.percent >= 0
                Layout.fillWidth: true
                Layout.bottomMargin: 14
                implicitHeight: 6
                radius: 3
                color: Adw.outline

                Rectangle {
                    width: parent.width * Math.max(0, Math.min(100, osd.percent)) / 100
                    height: parent.height
                    radius: 3
                    color: Adw.accentBg
                }
            }
        }
    }
}
