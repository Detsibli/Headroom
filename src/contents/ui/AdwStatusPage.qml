import QtQuick
import QtQuick.Layouts

// libadwaita status page: a big icon, a title and a description, for empty states
ColumnLayout {
    id: page

    property string iconName: ""
    property string title: ""
    property string description: ""
    default property alias extra: extraColumn.data

    spacing: 12

    AdwIcon {
        Layout.alignment: Qt.AlignHCenter
        Layout.bottomMargin: 24
        implicitWidth: 128
        implicitHeight: 128
        source: page.iconName
        dim: true
        opacity: 0.6
    }

    AdwLabel {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        text: page.title
        style: "title-1"
    }

    AdwLabel {
        Layout.fillWidth: true
        Layout.maximumWidth: 480
        Layout.alignment: Qt.AlignHCenter
        horizontalAlignment: Text.AlignHCenter
        visible: page.description !== ""
        text: page.description
    }

    ColumnLayout {
        id: extraColumn
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 24
        spacing: 12
    }
}
