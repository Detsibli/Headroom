import QtQuick
import QtQuick.Layouts

import io.github.headroom

// Battery icon, level bar and percentage for one headset
RowLayout {
    id: indicator

    property Device device: null
    property int barWidth: 120

    readonly property var battery: indicator.device?.battery ?? null
    readonly property int level: indicator.battery?.level ?? -1
    readonly property bool charging: indicator.battery?.status === DeviceBattery.Charging
    readonly property bool available: indicator.battery?.status === DeviceBattery.Available || indicator.charging

    visible: ((indicator.device?.capabilities ?? 0) & Device.Battery) !== 0
    spacing: 8

    AdwIcon {
        source: {
            if (!indicator.available)
                return "battery-missing";
            const tens = Math.max(0, Math.min(100, Math.round(indicator.level / 10) * 10));
            return "battery-" + String(tens).padStart(3, "0") + (indicator.charging ? "-charging" : "");
        }
    }

    AdwLevelBar {
        Layout.fillWidth: true
        Layout.preferredWidth: indicator.barWidth
        Layout.maximumWidth: indicator.barWidth
        Layout.minimumWidth: Math.min(indicator.barWidth, 40)
        visible: indicator.available && indicator.level >= 0
        from: 0
        to: 100
        value: indicator.level
        low: 20
        critical: 10
    }

    // The bar gives way on a narrow window; the percentage always shows whole
    AdwLabel {
        Layout.minimumWidth: implicitWidth
        wrapMode: Text.NoWrap
        font.features: { "tnum": 1 }
        text: {
            if (indicator.charging)
                return indicator.level > 0 ? i18nc("@info battery", "%1% · Charging", indicator.level) : i18nc("@info battery", "Charging");
            if (indicator.available && indicator.level >= 0)
                return i18nc("@info battery", "%1%", indicator.level);
            return i18nc("@info battery", "Battery unavailable");
        }
        dim: !indicator.available
    }
}
