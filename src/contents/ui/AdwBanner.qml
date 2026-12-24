import QtQuick
import QtQuick.Layouts

// libadwaita banner: a strip under the header bar for something that needs
// attention, with an optional button
Rectangle {
    id: banner

    property string text: ""
    property string buttonText: ""
    property bool warning: false
    signal buttonClicked

    Layout.fillWidth: true
    implicitHeight: visible ? Math.max(46, layout.implicitHeight + 12) : 0
    color: banner.warning ? Qt.alpha("#e5a50a", Adw.dark ? 0.3 : 0.25) : Qt.alpha(Adw.accentBg, Adw.dark ? 0.3 : 0.18)

    RowLayout {
        id: layout
        anchors.fill: parent
        anchors.leftMargin: 18
        anchors.rightMargin: 12
        spacing: 12

        AdwLabel {
            Layout.fillWidth: true
            text: banner.text
            horizontalAlignment: Text.AlignHCenter
        }

        AdwButton {
            visible: banner.buttonText !== ""
            text: banner.buttonText
            onClicked: banner.buttonClicked()
        }
    }
}
