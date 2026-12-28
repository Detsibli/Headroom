import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.settings as KirigamiSettings

// KDE's keyboard shortcut editor, opened from Preferences. KDE's standard
// "Configure" action (the tray menu's Preferences) opens it with no page named:
// that asks for Preferences instead.
KirigamiSettings.ConfigurationView {
    id: settingsView

    property var shortcutModel
    signal preferencesRequested

    modules: [
        KirigamiSettings.ConfigurationModule {
            moduleId: "shortcuts"
            text: i18nc("@action:inmenu", "Keyboard Shortcuts")
            icon.name: "configure-shortcuts"
            page: () => Qt.createComponent("org.kde.kirigamiaddons.statefulapp.private", 'ShortcutsEditor')
            initialProperties: () => ({
                        model: settingsView.shortcutModel
                    })
        }
    ]

    function open(defaultModule = '') {
        if (defaultModule === '') {
            settingsView.preferencesRequested();
            return;
        }
        const component = Qt.createComponent('org.kde.kirigamiaddons.settings.private', 'ConfigWindow');
        if (component.status === Component.Failed) {
            console.error(component.errorString());
            return;
        }
        root.restore();
        component.createObject(root, {
            "modality": Qt.ApplicationModal,
            "defaultModule": defaultModule,
            "modules": settingsView.modules,
            "width": Kirigami.Units.gridUnit * 36,
            "height": Kirigami.Units.gridUnit * 26,
            "title": i18nc("@title:window", "Keyboard Shortcuts")
        });
    }
}
