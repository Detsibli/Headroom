import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls

// A page with its own header bar and scrolling content held to a readable
// width, like libadwaita's navigation page with a preferences page inside.
// A back button shows when there is a page under it.
Item {
    id: page

    property string title: ""
    property string subtitle: ""
    property alias titleContent: header.titleContent
    property alias headerStart: startExtras.data
    property alias customTitle: header.customTitle
    property alias headerEnd: header.end
    property alias banners: bannerColumn.data
    property alias background: pageBackground.color
    default property alias content: contentColumn.data
    readonly property bool canGoBack: Controls.StackView.index > 0
    readonly property real scrollY: flick.contentY
    // A narrow window (a phone, or a window pushed to one side) gets smaller margins
    readonly property bool narrow: page.width < 520
    readonly property int margin: page.narrow ? 14 : Adw.pageMargin
    readonly property int topMargin: page.narrow ? 20 : Adw.pageTopMargin

    signal backRequested

    function goBack() {
        page.backRequested();
        page.Controls.StackView.view?.pop();
    }

    function scrollTo(y) {
        flick.contentY = Math.max(0, Math.min(y, flick.contentHeight - flick.height));
    }

    // The window draws the background (with its rounded corners)
    Rectangle {
        id: pageBackground
        anchors.fill: parent
        color: "transparent"
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        AdwHeaderBar {
            id: header
            title: page.title
            subtitle: page.subtitle
            raised: flick.contentY > 0

            start: [
                AdwButton {
                    visible: page.canGoBack
                    flat: true
                    iconName: "go-previous"
                    Accessible.name: i18nc("@action:button", "Back")
                    onClicked: page.goBack()
                },
                RowLayout {
                    id: startExtras
                    spacing: 6
                }
            ]
        }

        ColumnLayout {
            id: bannerColumn
            Layout.fillWidth: true
            Layout.fillHeight: false
            spacing: 0
        }

        Flickable {
            id: flick

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: contentColumn.implicitHeight + 2 * page.topMargin
            boundsBehavior: Flickable.StopAtBounds
            Controls.ScrollBar.vertical: AdwScrollBar {}

            ColumnLayout {
                id: contentColumn

                x: (flick.width - width) / 2
                y: page.topMargin
                width: Math.min(Adw.clampWidth, flick.width - 2 * page.margin)
                spacing: Adw.groupSpacing
            }
        }
    }
}
