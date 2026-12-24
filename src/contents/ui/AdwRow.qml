import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// libadwaita action row: a title, an optional subtitle and icon, and items at
// the end. When "activatable" it highlights on hover and can be clicked;
// "showArrow" adds a ">" for rows that open something.
T.AbstractButton {
    id: row

    readonly property bool isAdwRow: true
    property bool showSeparator: false

    property string title: ""
    property string subtitle: ""
    property string iconName: ""
    property bool activatable: false
    property bool showArrow: false
    property bool subtitleSelectable: false
    default property alias suffix: suffixRow.data
    property alias prefix: prefixRow.data

    width: parent ? parent.width : implicitWidth
    implicitWidth: contentGrid.implicitWidth + leftPadding + rightPadding
    implicitHeight: Math.max(Adw.rowHeight, contentGrid.implicitHeight + topPadding + bottomPadding)

    leftPadding: 16
    rightPadding: 16
    topPadding: 8
    bottomPadding: 8
    hoverEnabled: row.activatable
    focusPolicy: row.activatable ? Qt.StrongFocus : Qt.NoFocus
    opacity: row.enabled ? 1 : 0.5

    Accessible.name: row.title
    Accessible.description: row.subtitle

    background: Rectangle {
        color: !row.activatable ? "transparent" : (row.down ? Adw.fill(0.1) : (row.hovered ? Adw.fill(0.04) : "transparent"))

        Rectangle {
            visible: row.showSeparator
            width: parent.width
            height: 1
            color: Adw.separator
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            radius: Adw.cardRadius - 2
            color: "transparent"
            visible: row.visualFocus
            border.width: 2
            border.color: Qt.alpha(Adw.accentBg, 0.5)
        }
    }

    // On a narrow window the items at the end move under the title when the
    // title would otherwise be squeezed, like libadwaita's wrapping rows
    readonly property bool stacked: {
        if (!suffixRow.visible || !titleColumn.visible)
            return false;
        const prefixWidth = prefixRow.visible ? prefixRow.implicitWidth + contentGrid.columnSpacing : 0;
        const arrowWidth = row.showArrow ? arrow.implicitWidth + contentGrid.columnSpacing : 0;
        const titleRoom = row.availableWidth - prefixWidth - arrowWidth - suffixRow.implicitWidth - contentGrid.columnSpacing;
        const titleWants = Math.min(160, Math.max(titleLabel.implicitWidth, subtitleLabel.visible ? 100 : 0));
        return titleRoom < titleWants;
    }

    contentItem: GridLayout {
        id: contentGrid
        columnSpacing: 12
        rowSpacing: 10

        RowLayout {
            id: prefixRow
            Layout.row: 0
            Layout.column: 0
            // A row with no title gives its whole width to what it holds
            Layout.fillWidth: row.title === "" && row.subtitle === ""
            // Its own icon is always one child; anything more came through "prefix"
            visible: children.length > 1 || row.iconName !== ""
            spacing: 12

            AdwIcon {
                visible: row.iconName !== ""
                source: row.iconName
            }
        }

        ColumnLayout {
            id: titleColumn
            Layout.row: 0
            Layout.column: 1
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            visible: row.title !== "" || row.subtitle !== ""
            spacing: 2

            AdwLabel {
                id: titleLabel
                Layout.fillWidth: true
                visible: row.title !== ""
                text: row.title
            }

            AdwLabel {
                id: subtitleLabel
                Layout.fillWidth: true
                visible: row.subtitle !== "" && !row.subtitleSelectable
                text: row.subtitle
                style: "caption"
                dim: true
            }

            TextEdit {
                Layout.fillWidth: true
                visible: row.subtitle !== "" && row.subtitleSelectable
                text: row.subtitle
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.WrapAnywhere
                color: Adw.dimFg
                selectionColor: Adw.accentBg
                font.family: Adw.fontFamily
                font.pointSize: Adw.captionSize
            }
        }

        RowLayout {
            id: suffixRow
            Layout.row: row.stacked ? 1 : 0
            // Stacked, it lines up with the title
            Layout.column: row.stacked ? 1 : 2
            Layout.columnSpan: row.stacked ? 3 : 1
            Layout.alignment: row.stacked ? Qt.AlignLeft | Qt.AlignVCenter : Qt.AlignVCenter
            visible: children.length > 0
            spacing: 6
        }

        AdwIcon {
            id: arrow
            Layout.row: 0
            Layout.column: 3
            visible: row.showArrow
            source: "go-next"
        }
    }
}
