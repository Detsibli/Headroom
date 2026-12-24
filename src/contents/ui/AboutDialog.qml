import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

import io.github.headroom

// About Headroom, in the style of libadwaita's about dialog
AdwDialog {
    id: dialog

    preferredWidth: 420
    preferredHeight: 600

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 6

        Kirigami.Icon {
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: 12
            implicitWidth: 128
            implicitHeight: 128
            source: "headroom"
            fallback: "audio-headset"
        }

        AdwLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: Config.aboutData.displayName
            style: "title-1"
        }

        // The developer, as libadwaita's about dialog shows under the name
        AdwLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: "Detsibli"
        }

        AdwLabel {
            Layout.fillWidth: true
            Layout.topMargin: 6
            horizontalAlignment: Text.AlignHCenter
            text: Config.aboutData.shortDescription
            dim: true
        }

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 6
            implicitWidth: version.implicitWidth + 20
            implicitHeight: version.implicitHeight + 8
            radius: height / 2
            color: Qt.alpha(Adw.accentBg, 0.15)

            AdwLabel {
                id: version
                anchors.centerIn: parent
                text: Config.aboutData.version
                color: Adw.accentColor
                font.weight: Font.Bold
            }
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "Developer")

        AdwRow {
            iconName: "user-identity"
            title: "Detsibli"
            subtitle: "github.com/Detsibli"
            activatable: true
            showArrow: true
            onClicked: Qt.openUrlExternally("https://github.com/Detsibli")
        }
    }

    AdwGroup {
        title: i18nc("@title:group", "Credits")

        AdwRow {
            title: "HeadsetKontrol"
            subtitle: i18nc("@info", "By Trần Nam Tuấn. Headroom is based on it.")
            activatable: true
            showArrow: true
            onClicked: Qt.openUrlExternally("https://gitlab.com/TheBill2001/HeadsetKontrol")
        }

        AdwRow {
            title: "HeadsetControl"
            subtitle: i18nc("@info", "By Sapd and contributors. Talks to the headsets.")
            activatable: true
            showArrow: true
            onClicked: Qt.openUrlExternally("https://github.com/Sapd/HeadsetControl")
        }

        AdwRow {
            title: "HeSuVi"
            subtitle: i18nc("@info", "Surround sound profiles")
            activatable: true
            showArrow: true
            onClicked: Qt.openUrlExternally("https://sourceforge.net/projects/hesuvi/")
        }

        AdwRow {
            title: i18nc("@info:credit", "App Icon")
            subtitle: i18nc("@info", "Headset by Supreme Dreams from Noun Project (CC BY 3.0)")
            activatable: true
            showArrow: true
            onClicked: Qt.openUrlExternally("https://thenounproject.com/browse/icons/term/headset/")
        }
    }

    AdwGroup {
        AdwRow {
            title: i18nc("@label", "License")
            subtitle: i18nc("@info", "GNU General Public License, version 3")
            activatable: true
            showArrow: true
            onClicked: Qt.openUrlExternally("https://www.gnu.org/licenses/gpl-3.0.html")
        }
    }
}
