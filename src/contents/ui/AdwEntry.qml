import QtQuick
import QtQuick.Templates as T

// libadwaita text entry: a soft filled box with an accent ring when focused
T.TextField {
    id: control

    implicitWidth: 200
    implicitHeight: 34
    leftPadding: 9
    rightPadding: 9
    verticalAlignment: TextInput.AlignVCenter
    color: Adw.windowFg
    placeholderTextColor: Adw.dimFg
    selectionColor: Adw.accentBg
    selectedTextColor: Adw.accentFg
    font.family: Adw.fontFamily
    font.pointSize: Adw.bodySize
    selectByMouse: true
    // Keeps long text, and the text while scrolling, inside the box
    clip: true

    background: Rectangle {
        radius: Adw.buttonRadius
        color: Adw.fill(0.1)
        border.width: control.activeFocus ? 2 : 0
        border.color: Qt.alpha(Adw.accentBg, 0.6)
    }

    Text {
        x: control.leftPadding
        width: control.width - control.leftPadding - control.rightPadding
        height: control.height
        verticalAlignment: Text.AlignVCenter
        visible: !control.length && !control.preeditText
        text: control.placeholderText
        color: control.placeholderTextColor
        font: control.font
        elide: Text.ElideRight
    }
}
