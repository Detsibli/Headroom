import QtQuick

// A row with a switch; clicking anywhere on it flips the switch.
// Uses the row's own "checked" and "toggled" (it is a checkable button).
AdwRow {
    id: row

    activatable: true
    checkable: true

    AdwSwitch {
        focusPolicy: Qt.NoFocus
        checked: row.checked
        onToggled: {
            row.checked = checked;
            row.toggled();
        }
    }
}
