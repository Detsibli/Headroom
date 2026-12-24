import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// libadwaita button. "flat" has no fill until hovered; "suggested" and
// "destructive" are colored; "pill" is a wide rounded button; "circular" is
// a round icon button.
T.Button {
    id: button

    property bool suggested: false
    property bool destructive: false
    property bool pill: false
    property bool circular: false
    property string iconName: ""

    readonly property color fg: (button.suggested || button.destructive) ? Adw.accentFg : (button.destructive ? Adw.destructiveColor : Adw.windowFg)

    implicitWidth: Math.max(implicitBackgroundWidth, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight, implicitContentHeight + topPadding + bottomPadding)

    leftPadding: button.circular ? 0 : (button.pill ? 32 : (button.text ? 10 : 6))
    rightPadding: button.leftPadding
    topPadding: button.pill ? 10 : 5
    bottomPadding: button.topPadding
    opacity: button.enabled ? 1 : 0.5
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus

    font.family: Adw.fontFamily
    font.pointSize: Adw.bodySize
    font.weight: button.pill || button.suggested || button.destructive ? Font.Bold : Font.Normal

    background: Rectangle {
        implicitWidth: button.circular ? 34 : 24
        implicitHeight: button.circular ? 34 : (button.pill ? 0 : 34)
        radius: button.circular || button.pill ? height / 2 : Adw.buttonRadius
        color: {
            if (button.suggested || button.destructive) {
                const base = button.suggested ? Adw.accentBg : Adw.destructiveBg;
                if (button.down)
                    return Qt.darker(base, 1.2);
                return button.hovered ? Qt.lighter(base, 1.08) : base;
            }
            if (button.down || button.checked)
                return Adw.fill(button.flat ? 0.16 : 0.3);
            if (button.hovered)
                return Adw.fill(button.flat ? 0.07 : 0.15);
            return button.flat ? "transparent" : Adw.fill(0.1);
        }
        border.width: button.visualFocus ? 2 : 0
        border.color: Qt.alpha(Adw.accentBg, 0.5)

        Behavior on color {
            ColorAnimation {
                duration: Adw.fast
            }
        }
    }

    contentItem: RowLayout {
        spacing: 6

        AdwIcon {
            Layout.alignment: Qt.AlignCenter
            visible: button.iconName !== ""
            source: button.iconName
            color: button.fg
        }

        Text {
            Layout.alignment: Qt.AlignCenter
            visible: button.text !== ""
            text: button.text
            font: button.font
            color: button.fg
            elide: Text.ElideRight
        }
    }
}
