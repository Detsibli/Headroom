import QtQuick
import QtQuick.Templates as T

// libadwaita popover menu
T.Menu {
    id: menu

    implicitWidth: Math.max(implicitBackgroundWidth, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight, implicitContentHeight + topPadding + bottomPadding)
    padding: 6
    margins: 6
    overlap: 0

    enter: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: Adw.fast
        }
        NumberAnimation {
            property: "scale"
            from: 0.96
            to: 1
            duration: Adw.fast
            easing.type: Easing.OutCubic
        }
    }
    exit: Transition {
        NumberAnimation {
            property: "opacity"
            to: 0
            duration: 100
        }
    }

    delegate: AdwMenuItem {}

    contentItem: ListView {
        implicitHeight: contentHeight
        implicitWidth: {
            let w = 160;
            for (let i = 0; i < count; ++i) {
                const item = itemAtIndex(i);
                if (item)
                    w = Math.max(w, item.implicitWidth);
            }
            return w;
        }
        model: menu.contentModel
        interactive: Window.window ? contentHeight + menu.topPadding + menu.bottomPadding > Window.window.height : false
        clip: true
        currentIndex: menu.currentIndex
    }

    background: Rectangle {
        implicitWidth: 180
        radius: Adw.cardRadius
        color: Adw.popoverBg
        border.width: 1
        border.color: Adw.outline

        // Shadow
        Rectangle {
            z: -1
            anchors.fill: parent
            anchors.margins: -1
            anchors.topMargin: 1
            anchors.bottomMargin: -3
            radius: parent.radius + 1
            color: Adw.shadow
            opacity: 0.6
        }
    }
}
