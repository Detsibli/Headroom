import QtQuick
import QtQuick.Layouts

// A row that is a text field, with an Apply button that shows up once the
// text is changed (libadwaita's entry row with show-apply-button)
AdwRow {
    id: row

    property alias value: field.text
    property alias placeholderText: field.placeholderText
    property alias validator: field.validator
    property alias acceptableInput: field.acceptableInput
    property string applyText: ""
    property string appliedText: ""

    signal applied

    function apply() {
        if (!field.acceptableInput)
            return;
        row.appliedText = field.text;
        row.applied();
    }

    AdwEntry {
        id: field
        Layout.preferredWidth: Math.min(260, row.width * 0.5)
        onAccepted: row.apply()
    }

    AdwButton {
        visible: field.text !== row.appliedText
        suggested: true
        circular: row.applyText === ""
        iconName: row.applyText === "" ? "dialog-ok-apply" : ""
        text: row.applyText
        enabled: field.acceptableInput && field.text !== ""
        Accessible.name: i18nc("@action:button", "Apply")
        onClicked: row.apply()
    }
}
