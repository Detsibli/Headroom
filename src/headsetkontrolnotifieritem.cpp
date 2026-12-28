#include <QActionGroup>
#include <QDesktopServices>
#include <QMenu>

#include <KAboutData>
#include <KIconLoader>
#include <KSharedConfig>
#include <KConfigGroup>
#include <KLocalizedString>

#include "devicewheel.h"
#include "headsetcontrol.h"
#include "headsetkontrolapplication.h"
#include "headsetkontrolconfig.h"
#include "headsetkontrolnotifieritem.h"
#include "packageformat.h"
#include "profilemanager.h"

#include <QBuffer>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QImageReader>
#include <QPalette>
#include <QStandardPaths>
#include <QTimer>

using namespace Qt::Literals::StringLiterals;

HeadsetKontrolNotifierItem::HeadsetKontrolNotifierItem(HeadsetKontrolApplication *parent)
    : KStatusNotifierItem{parent}
    , m_parent{parent}
{
    m_menu = new QMenu();

    setStandardActionsEnabled(false);
    setStatus(KStatusNotifierItem::Active);
    setContextMenu(m_menu);

    m_menu->insertSection(nullptr, i18nc("@title:menu", "Help"));
    m_menu->addAction(m_parent->action(HeadsetKontrolApplication::AboutApp));

    m_menu->insertSection(nullptr, i18nc("@title:menu", "Actions"));
    m_menu->addAction(m_parent->action(HeadsetKontrolApplication::HeadsetControlStart));
    m_menu->addAction(m_parent->action(HeadsetKontrolApplication::HeadsetControlStop));
    m_menu->addAction(m_parent->action(HeadsetKontrolApplication::HeadsetControlRefresh));

    // The primary headset's wheel: Game/Chat dial when checked, system volume otherwise
    m_wheelAction = m_menu->addAction(QIcon::fromTheme(u"audio-headset"_s), i18nc("@action:inmenu", "Wheel controls Game/Chat mix"));
    m_wheelAction->setCheckable(true);
    m_wheelAction->setEnabled(false);
    connect(m_wheelAction, &QAction::triggered, this, [this](bool checked) {
        if (m_primaryDevice)
            m_primaryDevice->wheel()->setMode(checked ? DeviceWheel::GameChat : DeviceWheel::Volume);
    });

    // Saved profiles: the active one is checked
    m_profilesMenu = new QMenu();
    m_profilesMenu->setTitle(i18nc("@title:menu", "Profile"));
    m_profilesMenu->setIcon(QIcon::fromTheme(u"bookmarks"_s));
    m_menu->addMenu(m_profilesMenu);
    updateProfilesMenu();
    connect(ProfileManager::instance(), &ProfileManager::profilesChanged, this, &HeadsetKontrolNotifierItem::updateProfilesMenu);

    m_deviceListMenu = new QMenu();
    m_deviceListMenu->setTitle(i18nc("@title:menu", "Show device"));
    m_menu->addMenu(m_deviceListMenu);

    m_devicePrimaryMenu = new QMenu();
    m_devicePrimaryMenu->setTitle(i18nc("@title:menu", "Select primary device"));
    m_menu->addMenu(m_devicePrimaryMenu);

    onDevicesChanged();
    connect(HeadsetControl::instance(), &HeadsetControl::devicesChanged, this, &HeadsetKontrolNotifierItem::onDevicesChanged);

    m_menu->insertSection(nullptr, i18nc("@title:menu", "Settings"));
    m_menu->addAction(m_parent->action(HeadsetKontrolApplication::KeyBindings));
    m_menu->addAction(m_parent->action(HeadsetKontrolApplication::Preferences));
    m_menu->addAction(m_parent->action(HeadsetKontrolApplication::ConfigureNotifications));

    m_menu->addSeparator();
    m_menu->addAction(m_parent->action(HeadsetKontrolApplication::Quit));

    connect(this, &HeadsetKontrolNotifierItem::activateRequested, parent, &HeadsetKontrolApplication::showWindow);

    connect(HeadsetControl::instance(), &HeadsetControl::devicesChanged, this, &HeadsetKontrolNotifierItem::updatePrimaryDevice);

    connect(HeadsetKontrolConfig::instance(), &HeadsetKontrolConfig::PrimaryChanged, this, &HeadsetKontrolNotifierItem::updatePrimaryDevice);

    setTrayIcon(u"headroom"_s);

    connect(HeadsetKontrolConfig::instance(), &HeadsetKontrolConfig::TrayIconStyleChanged, this, [this]() {
        // Once a run is enough, however many times it's clicked
        if (!std::exchange(m_desktopIconsRefreshed, true))
            refreshDesktopIcons();
        update();
    });
    // Monochrome icons sent as pictures follow the theme's text color
    qApp->installEventFilter(this);
}

bool HeadsetKontrolNotifierItem::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == qApp && event->type() == QEvent::ApplicationPaletteChange && HeadsetKontrolConfig::instance()->trayIconStyle() == "monochrome"_L1)
        QTimer::singleShot(0, this, &HeadsetKontrolNotifierItem::update);
    return KStatusNotifierItem::eventFilter(watched, event);
}

// The panel, running since before Headroom's icons were installed (or with
// only some of them there), keeps the icons it found then: asked for
// "headroom-symbolic" when only "headroom" existed, it shows the colored icon
// for both until it restarts. Telling the desktop that icons changed has it
// look again. That's once for each version installed, and on picking a style.
void HeadsetKontrolNotifierItem::refreshDesktopIcons()
{
    if (PackageFormat::isSelfContained())
        return;
    KIconLoader::emitChange(KIconLoader::Panel);
    KSharedConfig::openStateConfig()->group(u"Tray"_s).writeEntry("IconsRefreshedFor", QCoreApplication::applicationVersion());
}

// The tray draws icons by name from the system icon theme. Before Headroom is
// installed its icons aren't there, so send the built-in picture instead.
void HeadsetKontrolNotifierItem::setTrayIcon(const QString &iconName)
{
    // Monochrome: the "-symbolic" icons, which Plasma draws in the panel's text color
    const bool monochrome = HeadsetKontrolConfig::instance()->trayIconStyle() == "monochrome"_L1;
    const QString name = monochrome ? iconName + u"-symbolic"_s : iconName;

    // An AppImage's or Flatpak's icons are only visible from inside it
    for (const auto &dir : {u"apps"_s, u"status"_s}) {
        if (!PackageFormat::isSelfContained() && !QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"icons/hicolor/scalable/%1/%2.svg"_s.arg(dir, name)).isEmpty()) {
            if (KSharedConfig::openStateConfig()->group(u"Tray"_s).readEntry("IconsRefreshedFor") != QCoreApplication::applicationVersion())
                refreshDesktopIcons();
            setIconByName(name);
            return;
        }
    }
    QFile file(u":/icons/%1.svg"_s.arg(name));
    if (!file.open(QIODevice::ReadOnly)) {
        setIconByName(name);
        return;
    }
    if (!monochrome) {
        setIconByPixmap(QIcon(file.fileName()));
        return;
    }

    // Draw the monochrome icon in the theme's text color, as Plasma would
    QByteArray svg = file.readAll();
    svg.replace("#232629", QGuiApplication::palette().color(QPalette::WindowText).name().toLatin1());
    QIcon icon;
    for (const int size : {16, 22, 24, 32, 44, 48, 64}) {
        QBuffer buffer(&svg);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, "svg");
        reader.setScaledSize(QSize(size, size));
        icon.addPixmap(QPixmap::fromImage(reader.read()));
    }
    setIconByPixmap(icon);
}

HeadsetKontrolNotifierItem::~HeadsetKontrolNotifierItem()
{
}

void HeadsetKontrolNotifierItem::onDevicesChanged()
{
    m_deviceListMenu->clear();
    m_devicePrimaryMenu->clear();

    const auto devices = HeadsetControl::instance()->devices();
    for (const auto device : devices) {
        auto action = m_deviceListMenu->addAction(device->product().length() > 0 ? device->product() : device->device());
        connect(action, &QAction::triggered, device, [this, device]() {
            Q_EMIT m_parent->showDevice(device);
        });

        action = m_devicePrimaryMenu->addAction(device->product().length() > 0 ? device->product() : device->device());
        action->setCheckable(true);
        action->setChecked(device->setPrimaryAction()->isChecked());
        connect(action, &QAction::triggered, device->setPrimaryAction(), [this, device]() {
            device->setPrimaryAction()->trigger();
            this->setPrimaryDevice(device);
        });
    }
}

void HeadsetKontrolNotifierItem::updatePrimaryDevice()
{
    if (HeadsetControl::instance()->devices().length() <= 0)
        return setPrimaryDevice(nullptr);

    auto primary = HeadsetKontrolConfig::instance()->primary();
    if (primary.length() < 2) {
        return setPrimaryDevice(HeadsetControl::instance()->devices().at(0));
    }

    auto device = HeadsetControl::instance()->getDevice(primary.at(0), primary.at(1));
    setPrimaryDevice(device);
}

void HeadsetKontrolNotifierItem::update()
{
    QStringList subtitles;

    if (m_primaryDevice == nullptr) {
        setTrayIcon(u"headroom"_s);

        subtitles << i18nc("@info:tooltip", "No device found");
    } else {
        setTrayIcon(m_primaryDevice->battery()->batteryIconName());

        subtitles << i18nc("@info:tooltip", "Device: %1", m_primaryDevice->device());

        if (m_primaryDevice->battery()->status() == HeadsetControlDeviceBattery::Available
            || m_primaryDevice->battery()->status() == HeadsetControlDeviceBattery::Charging) {
            if (m_primaryDevice->battery()->level() >= 0) {
                const QString timeLeft = m_primaryDevice->battery()->timeLeftText();
                if (timeLeft.isEmpty())
                    subtitles << i18nc("@info:tooltip", "Battery: %1%", m_primaryDevice->battery()->level());
                else
                    subtitles << i18nc("@info:tooltip %2 is e.g. 'About 9 h left'", "Battery: %1% · %2", m_primaryDevice->battery()->level(), timeLeft);
            } else {
                subtitles << i18nc("@info:tooltip", "Battery: Charging");
            }
        }

        if (m_primaryDevice->capabilities().testFlag(HeadsetControlDevice::ChatMix)) {
            subtitles << i18nc("@info:tooltip", "Chat-Mix: %1", m_primaryDevice->chatMix());
        }

        const auto wheel = m_primaryDevice->wheel();
        if (wheel->mode() == DeviceWheel::GameChat) {
            subtitles << i18nc("@info:tooltip %1 and %2 are volume percentages", "Wheel: Game %1% · Chat %2%", wheel->gameVolume(), wheel->chatVolume());
        }

        if (HeadsetControl::instance()->devices().length() > 1) {
            subtitles
                << (u"<i>%1</i>"_s)
                       .arg(i18ncp("@info:tooltip", "Found %1 other device", "Found %1 other devices", HeadsetControl::instance()->devices().length() - 1));
        }
    }

    m_wheelAction->setEnabled(m_primaryDevice != nullptr && !m_primaryDevice->wheel()->busy());
    m_wheelAction->setChecked(m_primaryDevice != nullptr && m_primaryDevice->wheel()->mode() == DeviceWheel::GameChat);

    setToolTipTitle(KAboutData::applicationData().displayName());
    setToolTipSubTitle(subtitles.join("<br>"_L1));
}

void HeadsetKontrolNotifierItem::setPrimaryDevice(HeadsetControlDevice *device)
{
    if (m_primaryDevice != nullptr) {
        disconnect(m_primaryDevice->battery(), nullptr, this, nullptr);
        disconnect(m_primaryDevice->wheel(), nullptr, this, nullptr);
    }

    m_primaryDevice = device;

    if (m_primaryDevice != nullptr) {
        connect(m_primaryDevice->battery(), &HeadsetControlDeviceBattery::levelChanged, this, &HeadsetKontrolNotifierItem::update);
        connect(m_primaryDevice->battery(), &HeadsetControlDeviceBattery::statusChanged, this, &HeadsetKontrolNotifierItem::update);
        connect(m_primaryDevice->battery(), &HeadsetControlDeviceBattery::minutesLeftChanged, this, &HeadsetKontrolNotifierItem::update);
        connect(m_primaryDevice->wheel(), &DeviceWheel::modeChanged, this, &HeadsetKontrolNotifierItem::update);
        connect(m_primaryDevice->wheel(), &DeviceWheel::balanceChanged, this, &HeadsetKontrolNotifierItem::update);
        connect(m_primaryDevice->wheel(), &DeviceWheel::busyChanged, this, &HeadsetKontrolNotifierItem::update);
        if (m_primaryDevice->capabilities().testFlag(HeadsetControlDevice::ChatMix)) {
            connect(m_primaryDevice, &HeadsetControlDevice::chatMixChanged, this, &HeadsetKontrolNotifierItem::update);
        }
    }

    update();
}

void HeadsetKontrolNotifierItem::updateProfilesMenu()
{
    m_profilesMenu->clear();
    const auto profiles = ProfileManager::instance()->profiles();
    // Hidden until there's a profile to pick
    m_profilesMenu->menuAction()->setVisible(!profiles.isEmpty());
    auto group = new QActionGroup(m_profilesMenu);
    for (const auto &value : profiles) {
        const auto profile = value.toMap();
        auto action = m_profilesMenu->addAction(QIcon::fromTheme(profile.value(u"iconName"_s).toString()), profile.value(u"name"_s).toString());
        action->setCheckable(true);
        action->setChecked(profile.value(u"active"_s).toBool());
        action->setActionGroup(group);
        const QString id = profile.value(u"id"_s).toString();
        connect(action, &QAction::triggered, this, [id]() {
            ProfileManager::instance()->apply(id, true);
        });
    }
}
