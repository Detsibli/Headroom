import QtQuick
import QtQuick.Layouts

// A row with a number and − / + buttons, like libadwaita's spin row
AdwRow {
    id: row

    property int from: 0
    property int to: 100
    property int stepSize: 1
    property int value: 0
    property var textFromValue: v => String(v)

    signal valueModified

    function setValue(v) {
        const clamped = Math.max(row.from, Math.min(row.to, v));
        if (clamped === row.value)
            return;
        row.value = clamped;
        row.valueModified();
    }

    AdwButton {
        flat: true
        circular: true
        iconName: "value-decrease"
        enabled: row.value > row.from
        onClicked: row.setValue(row.value - row.stepSize)
        Accessible.name: i18nc("@action:button", "Less")
        autoRepeat: true
    }

    AdwLabel {
        Layout.minimumWidth: 70
        horizontalAlignment: Text.AlignHCenter
        text: row.textFromValue(row.value)
        font.features: { "tnum": 1 }
        wrapMode: Text.NoWrap
    }

    AdwButton {
        flat: true
        circular: true
        iconName: "value-increase"
        enabled: row.value < row.to
        onClicked: row.setValue(row.value + row.stepSize)
        Accessible.name: i18nc("@action:button", "More")
        autoRepeat: true
    }
}
