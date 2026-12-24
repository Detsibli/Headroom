pragma Singleton

import QtQuick

// Colors, fonts and sizes in the style of GNOME's libadwaita.
// Follows the system's light/dark preference and accent color.
QtObject {
    id: adw

    // "system", "light" or "dark", from Preferences
    property string scheme: Config.colorScheme
    readonly property bool dark: adw.scheme === "dark" || (adw.scheme !== "light" && Qt.styleHints.colorScheme === Qt.ColorScheme.Dark)

    // System accent (KDE's accent color), like libadwaita does through the portal
    readonly property SystemPalette systemPalette: SystemPalette {
        colorGroup: SystemPalette.Active
    }
    readonly property color accentBg: adw.systemPalette.accent.valid && adw.systemPalette.accent.a > 0 ? adw.systemPalette.accent : "#3584e4"
    readonly property color accentFg: "#ffffff"
    // Accent used as text or icon color on the window background
    readonly property color accentColor: adw.dark ? Qt.lighter(adw.accentBg, 1.45) : Qt.darker(adw.accentBg, 1.25)

    readonly property color windowBg: adw.dark ? "#222226" : "#fafafb"
    readonly property color windowFg: adw.dark ? "#ffffff" : Qt.rgba(0, 0, 6 / 255, 0.8)
    readonly property color viewBg: adw.dark ? "#1d1d20" : "#ffffff"
    readonly property color headerBg: adw.windowBg
    readonly property color headerShade: adw.dark ? Qt.rgba(0, 0, 0.02, 0.36) : Qt.rgba(0, 0, 0.02, 0.12)
    readonly property color cardBg: adw.dark ? Qt.rgba(1, 1, 1, 0.08) : "#ffffff"
    readonly property color cardShade: adw.dark ? Qt.rgba(0, 0, 0.02, 0.36) : Qt.rgba(0, 0, 0.02, 0.09)
    readonly property color popoverBg: adw.dark ? "#36363a" : "#ffffff"
    readonly property color dialogBg: adw.dark ? "#36363a" : "#fafafb"
    readonly property color separator: adw.dark ? Qt.rgba(0, 0, 0.02, 0.36) : Qt.rgba(0, 0, 0.02, 0.1)
    readonly property color outline: adw.dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(0, 0, 0.02, 0.15)
    readonly property color shadow: Qt.rgba(0, 0, 0.02, adw.dark ? 0.5 : 0.2)

    readonly property color dimFg: Qt.alpha(adw.windowFg, adw.dark ? 0.55 : 0.55)
    readonly property color destructiveBg: "#e01b24"
    readonly property color destructiveColor: adw.dark ? "#ff7b63" : "#c30000"
    readonly property color successColor: adw.dark ? "#78e9ab" : "#007c3d"
    readonly property color warningColor: adw.dark ? "#ffc252" : "#905400"
    readonly property color errorColor: adw.destructiveColor

    // Translucent fills over any background, as libadwaita draws buttons
    function fill(amount) {
        return Qt.alpha(adw.windowFg, amount);
    }

    // Fonts: Adwaita Sans when found (see main.cpp), otherwise the system font
    readonly property string fontFamily: Qt.application.font.family
    readonly property real bodySize: 11
    readonly property real captionSize: 9
    readonly property real headingSize: 11
    readonly property real title1Size: 20
    readonly property real title2Size: 15
    readonly property real title4Size: 13

    // Sizes from libadwaita's stylesheet
    readonly property int cardRadius: 12
    readonly property int buttonRadius: 6
    readonly property int windowRadius: 12
    readonly property int rowHeight: 50
    readonly property int headerHeight: 47
    readonly property int groupSpacing: 30
    readonly property int pageMargin: 28
    readonly property int pageTopMargin: 32
    readonly property int clampWidth: 600

    readonly property int fast: 150
    readonly property int slow: 250
}
