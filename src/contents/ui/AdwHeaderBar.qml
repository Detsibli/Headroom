import QtQuick
import QtQuick.Layouts

// libadwaita header bar: the window's title bar, with buttons at the start
// and end, a centered title, and the window buttons. Drag it to move the
// window; double-click to maximize.
Rectangle {
    id: bar

    property string title: ""
    property string subtitle: ""
    // Replaces the title, e.g. with a menu button
    property alias titleContent: titleArea.data
    // Hides the plain title in favor of titleContent
    property bool customTitle: false
    property alias start: startRow.data
    property alias end: endRow.data
    property bool showWindowButtons: true
    // Draws a line under the bar, for content scrolled under it
    property bool raised: false

    Layout.fillWidth: true
    implicitHeight: Adw.headerHeight
    // Same as the window background, which shows through (and keeps its rounded corners)
    color: "transparent"

    // Moving and maximizing; buttons on top take their own clicks
    TapHandler {
        acceptedButtons: Qt.LeftButton
        gesturePolicy: TapHandler.DragThreshold
        onDoubleTapped: {
            const w = bar.Window.window;
            if (w)
                w.visibility === Window.Maximized ? w.showNormal() : w.showMaximized();
        }
    }
    DragHandler {
        target: null
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        onActiveChanged: {
            if (active && bar.Window.window)
                bar.Window.window.startSystemMove();
        }
    }

    RowLayout {
        id: startRow
        anchors.left: parent.left
        anchors.leftMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6
    }

    RowLayout {
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 12

        RowLayout {
            id: endRow
            spacing: 6
        }

        AdwWindowButtons {
            visible: bar.showWindowButtons
        }
    }

    Item {
        id: titleArea

        readonly property real startSide: startRow.x + startRow.width + 12
        readonly property real endSide: bar.width - endRow.parent.x + 12
        readonly property real centeredWidth: bar.width - 2 * Math.max(startSide, endSide)
        // Centered on the window while it fits, else in the room between the buttons
        readonly property bool centered: bar.customTitle || centeredWidth >= titleLabel.implicitWidth

        x: centered ? Math.max(startSide, endSide) : startSide
        width: Math.max(0, centered ? centeredWidth : bar.width - startSide - endSide)
        height: parent.height

        ColumnLayout {
            anchors.centerIn: parent
            width: parent.width
            visible: !bar.customTitle
            spacing: 0

            AdwLabel {
                id: titleLabel
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: bar.title
                style: "heading"
                wrapMode: Text.NoWrap
            }

            AdwLabel {
                Layout.fillWidth: true
                visible: bar.subtitle !== ""
                horizontalAlignment: Text.AlignHCenter
                text: bar.subtitle
                style: "caption"
                dim: true
                wrapMode: Text.NoWrap
            }
        }
    }

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Adw.headerShade
        opacity: bar.raised ? 1 : 0

        Behavior on opacity {
            NumberAnimation {
                duration: Adw.fast
            }
        }
    }
}
