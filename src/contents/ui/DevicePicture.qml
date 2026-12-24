import QtQuick
import org.kde.kirigami as Kirigami

import io.github.headroom

// A headset's picture in a circle, glowing in the headset's light color while
// its lights are on. The picture is an icon, or one the user chose.
Item {
    id: picture

    property Device device: null
    // Diameter of the circle; the glow reaches a little past it
    property real size: 112

    readonly property bool custom: picture.device?.hasCustomPicture ?? false
    readonly property int caps: picture.device?.capabilities ?? 0
    readonly property bool lightsOn: picture.device?.light ?? false

    implicitWidth: Math.round(picture.size * 1.2)
    implicitHeight: implicitWidth

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: (picture.caps & Device.LightColor) !== 0 ? (picture.device?.lightColor ?? Adw.accentBg) : Adw.accentBg
        opacity: picture.lightsOn ? 0.28 : 0

        Behavior on color {
            ColorAnimation {
                duration: Adw.slow
            }
        }
        Behavior on opacity {
            NumberAnimation {
                duration: Adw.slow
            }
        }
    }

    Rectangle {
        anchors.centerIn: parent
        width: picture.size
        height: picture.size
        radius: width / 2
        color: Adw.cardBg
        border.width: 1
        border.color: Adw.cardShade
    }

    Kirigami.Icon {
        anchors.centerIn: parent
        // A picture of the user's own may be a photo: kept inside the circle
        width: Math.round(picture.size * (picture.custom ? 0.7 : 0.64))
        height: width
        source: picture.device?.picture ?? "audio-headset"
        fallback: "audio-headset"
        smooth: true
    }
}
