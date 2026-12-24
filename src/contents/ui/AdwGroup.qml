import QtQuick
import QtQuick.Layouts

// libadwaita preferences group: a heading, an optional description, and its
// rows in one rounded "boxed list" card with lines between them.
// Items that aren't rows (no "isAdwRow") are placed under the card.
ColumnLayout {
    id: group

    property string title: ""
    property string description: ""
    // Shown at the right of the heading, e.g. a button
    property alias headerSuffix: suffix.data
    default property alias rows: list.data
    property alias footer: footerColumn.data

    Layout.fillWidth: true
    spacing: 12

    // Callers hide a whole group themselves. The group never hides itself:
    // a hidden parent makes its rows count as hidden too, and it would stay hidden.
    property bool hasVisibleRows: false

    function relayout() {
        let first = true;
        let any = false;
        for (let i = 0; i < list.children.length; ++i) {
            const row = list.children[i];
            if (!row.visible || row.isAdwRow === undefined)
                continue;
            row.showSeparator = !first;
            first = false;
            any = true;
        }
        group.hasVisibleRows = any;
    }

    RowLayout {
        Layout.fillWidth: true
        visible: group.title !== "" || group.description !== "" || suffix.children.length > 0
        spacing: 6

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            AdwLabel {
                Layout.fillWidth: true
                visible: group.title !== ""
                text: group.title
                style: "heading"
            }

            AdwLabel {
                Layout.fillWidth: true
                visible: group.description !== ""
                text: group.description
                dim: true
            }
        }

        RowLayout {
            id: suffix
            Layout.alignment: Qt.AlignBottom
        }
    }

    Rectangle {
        Layout.fillWidth: true
        // Collapses (rather than hides) when all rows are hidden
        implicitHeight: group.hasVisibleRows ? list.implicitHeight : 0
        radius: Adw.cardRadius
        color: Adw.cardBg
        border.width: group.hasVisibleRows ? 1 : 0
        border.color: Adw.cardShade
        clip: true

        Column {
            id: list
            width: parent.width

            onChildrenChanged: group.relayout()
        }
    }

    ColumnLayout {
        id: footerColumn
        Layout.fillWidth: true
        visible: children.length > 0
        spacing: 6
    }

    // Rows can show and hide; keep the separators right
    Instantiator {
        model: list.children.length
        delegate: Connections {
            required property int index
            target: list.children[index] ?? null
            ignoreUnknownSignals: true
            function onVisibleChanged() {
                group.relayout();
            }
        }
    }

    Component.onCompleted: group.relayout()
}
