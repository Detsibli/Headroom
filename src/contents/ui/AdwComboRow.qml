import QtQuick
import QtQuick.Layouts

// A row that shows the chosen item and opens a menu of the others.
// "model" is a list of objects; "textRole" and "valueRole" pick their fields.
AdwRow {
    id: row

    property var model: []
    property string textRole: "display"
    property string valueRole: "value"
    property int currentIndex: -1
    readonly property var currentValue: row.currentIndex >= 0 && row.currentIndex < row.count ? row.itemValue(row.currentIndex) : undefined
    readonly property int count: row.model ? row.model.length : 0

    signal activated(int index)

    function itemText(i) {
        const item = row.model[i];
        return typeof item === "object" ? item[row.textRole] : String(item);
    }
    function itemValue(i) {
        const item = row.model[i];
        return typeof item === "object" ? item[row.valueRole] : item;
    }
    function indexOfValue(value) {
        for (let i = 0; i < row.count; ++i) {
            if (row.itemValue(i) === value)
                return i;
        }
        return -1;
    }

    activatable: true
    onClicked: menu.popup(row, row.width - menu.width - 6, row.height - 6)

    AdwLabel {
        Layout.maximumWidth: row.width * 0.5
        text: row.currentIndex >= 0 && row.currentIndex < row.count ? row.itemText(row.currentIndex) : ""
        dim: true
        wrapMode: Text.NoWrap
        elide: Text.ElideRight
    }

    AdwIcon {
        source: "arrow-down"
    }

    AdwMenu {
        id: menu

        Repeater {
            model: row.count
            delegate: AdwMenuItem {
                required property int index
                text: row.itemText(index)
                checkable: true
                checked: index === row.currentIndex
                onTriggered: {
                    row.currentIndex = index;
                    row.activated(index);
                }
            }
        }
    }
}
