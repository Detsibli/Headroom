#include "profilemanager.h"
#include "osd.h"

#include <QColor>
#include <QCoreApplication>
#include <QUuid>
#include <qapplicationstatic.h>

#include <KConfigGroup>
#include <KLocalizedString>

#include "devicesurround.h"
#include "devicewheel.h"
#include "virtualsurround.h"
#include "headsetcontrol.h"
#include "headsetcontroldevice.h"
#include "headsetkontrolconfig.h"

using namespace Qt::Literals::StringLiterals;

Q_APPLICATION_STATIC(ProfileManager, s_profileManager, QCoreApplication::instance())

namespace
{
// Entries a profile can hold
const auto WheelKey = u"WheelMode"_s; // "volume" or "game-chat"
const auto LightKey = u"Light"_s; // bool
const auto LightColorKey = u"LightColor"_s; // "#rrggbb"
const auto SurroundKey = u"Surround"_s; // bool
const auto SidetoneKey = u"Sidetone"_s; // 0-128

KConfigGroup profilesGroup()
{
    return HeadsetKontrolConfig::instance()->config()->group(u"Profiles"_s);
}

KConfigGroup profileGroup(const QString &id)
{
    return profilesGroup().group(id);
}
}

ProfileManager::ProfileManager(QObject *parent)
    : QObject(parent)
{
    QQmlEngine::setObjectOwnership(this, QQmlEngine::CppOwnership);

    // Settings change in bursts (a profile changes several): look once they settle
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(100);
    connect(&m_refreshTimer, &QTimer::timeout, this, &ProfileManager::refresh);

    connect(HeadsetControl::instance(), &HeadsetControl::devicesChanged, this, [this]() {
        watchDevices();
        runPendingCommand();
    });
    connect(VirtualSurround::instance(), &VirtualSurround::outputDevicesChanged, this, &ProfileManager::runPendingCommand);
    watchDevices();
    m_order = readOrder();
    refresh();
}

ProfileManager *ProfileManager::create(QQmlEngine *, QJSEngine *)
{
    return instance();
}

ProfileManager *ProfileManager::instance()
{
    return s_profileManager;
}

QVariantList ProfileManager::profiles() const
{
    return m_list;
}

QString ProfileManager::activeId() const
{
    return m_activeId;
}

QStringList ProfileManager::readOrder() const
{
    return profilesGroup().readEntry(u"Order"_s, QStringList());
}

void ProfileManager::writeOrder(const QStringList &order)
{
    m_order = order;
    auto group = profilesGroup();
    group.writeEntry(u"Order"_s, order);
    group.sync();
}

QString ProfileManager::newId() const
{
    return u"Profile-"_s + QUuid::createUuid().toString(QUuid::Id128).left(8);
}

HeadsetControlDevice *ProfileManager::primaryDevice() const
{
    const auto primary = HeadsetKontrolConfig::instance()->primary();
    if (primary.size() >= 2) {
        if (auto device = HeadsetControl::instance()->getDevice(primary.at(0), primary.at(1)))
            return device;
    }
    const auto devices = HeadsetControl::instance()->devices();
    return devices.isEmpty() ? nullptr : devices.first();
}

QVariantMap ProfileManager::currentSetup() const
{
    QVariantMap setup;
    auto device = primaryDevice();
    if (!device)
        return setup;

    setup.insert(WheelKey, device->wheel()->mode() == DeviceWheel::GameChat ? u"game-chat"_s : u"volume"_s);
    setup.insert(SurroundKey, device->surround()->enabled());
    const auto caps = device->capabilities();
    if (caps.testFlag(HeadsetControlDevice::Light) || caps.testFlag(HeadsetControlDevice::LightColor)) {
        setup.insert(LightKey, device->light());
        if (caps.testFlag(HeadsetControlDevice::LightColor) && device->light())
            setup.insert(LightColorKey, device->lightColor().name(QColor::HexRgb));
    }
    if (caps.testFlag(HeadsetControlDevice::Sidetone))
        setup.insert(SidetoneKey, device->sidetone());
    return setup;
}

void ProfileManager::writeProfile(const QString &id, const QString &name, const QString &iconName, const QVariantMap &setup)
{
    auto group = profileGroup(id);
    group.deleteGroup();
    group = profileGroup(id);
    group.writeEntry(u"Name"_s, name);
    group.writeEntry(u"Icon"_s, iconName);
    for (auto it = setup.cbegin(); it != setup.cend(); ++it)
        group.writeEntry(it.key(), it.value());
    group.sync();
}

QVariantMap ProfileManager::readSetup(const QString &id) const
{
    QVariantMap setup;
    const auto group = profileGroup(id);
    if (group.hasKey(WheelKey))
        setup.insert(WheelKey, group.readEntry(WheelKey, QString()));
    if (group.hasKey(LightKey))
        setup.insert(LightKey, group.readEntry(LightKey, false));
    if (group.hasKey(LightColorKey))
        setup.insert(LightColorKey, group.readEntry(LightColorKey, QString()));
    if (group.hasKey(SurroundKey))
        setup.insert(SurroundKey, group.readEntry(SurroundKey, false));
    if (group.hasKey(SidetoneKey))
        setup.insert(SidetoneKey, group.readEntry(SidetoneKey, 0));
    return setup;
}

QString ProfileManager::saveCurrent(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty())
        return QString();
    const QString id = newId();
    writeProfile(id, trimmed, u"bookmarks"_s, currentSetup());
    writeOrder(m_order + QStringList{id});
    refresh();
    return id;
}

void ProfileManager::updateFromCurrent(const QString &id)
{
    if (!m_order.contains(id))
        return;
    const auto group = profileGroup(id);
    writeProfile(id, group.readEntry(u"Name"_s, QString()), group.readEntry(u"Icon"_s, u"bookmarks"_s), currentSetup());
    refresh();
}

QString ProfileManager::addPreset(const QString &preset)
{
    QVariantMap setup;
    QString name;
    QString icon;
    if (preset == "gaming"_L1) {
        name = i18nc("@item profile name", "Gaming");
        icon = u"input-gaming"_s;
        setup.insert(WheelKey, u"game-chat"_s);
        setup.insert(LightKey, true);
    } else if (preset == "calls"_L1) {
        name = i18nc("@item profile name", "Calls");
        icon = u"call-start"_s;
        setup.insert(WheelKey, u"volume"_s);
        setup.insert(LightKey, false);
    } else {
        return QString();
    }
    const QString id = newId();
    writeProfile(id, name, icon, setup);
    writeOrder(m_order + QStringList{id});
    refresh();
    return id;
}

void ProfileManager::rename(const QString &id, const QString &name)
{
    const QString trimmed = name.trimmed();
    if (!m_order.contains(id) || trimmed.isEmpty())
        return;
    auto group = profileGroup(id);
    group.writeEntry(u"Name"_s, trimmed);
    group.sync();
    refresh();
}

void ProfileManager::remove(const QString &id)
{
    if (!m_order.contains(id))
        return;
    auto group = profileGroup(id);
    group.deleteGroup();
    QStringList order = m_order;
    order.removeAll(id);
    writeOrder(order);
    refresh();
}

void ProfileManager::apply(const QString &id, bool announce)
{
    if (!m_order.contains(id))
        return;
    const auto setup = readSetup(id);

    for (auto device : HeadsetControl::instance()->devices()) {
        const auto caps = device->capabilities();

        // Surround first: the Game/Chat outputs are built around it
        if (setup.contains(SurroundKey))
            device->surround()->setEnabled(setup.value(SurroundKey).toBool());

        if (setup.contains(WheelKey))
            device->wheel()->setMode(setup.value(WheelKey).toString() == "game-chat"_L1 ? DeviceWheel::GameChat : DeviceWheel::Volume);

        if (setup.contains(LightKey) && (caps.testFlag(HeadsetControlDevice::Light) || caps.testFlag(HeadsetControlDevice::LightColor))) {
            const bool on = setup.value(LightKey).toBool();
            const QColor color(setup.value(LightColorKey).toString());
            // A color also turns the lights on
            if (on && color.isValid() && caps.testFlag(HeadsetControlDevice::LightColor))
                device->setLightColor(color);
            device->setLight(on);
        }

        if (setup.contains(SidetoneKey) && caps.testFlag(HeadsetControlDevice::Sidetone))
            device->setSidetone(setup.value(SidetoneKey).toInt());
    }

    if (announce)
        this->announce(profileGroup(id).readEntry(u"Name"_s, QString()));
    m_refreshTimer.start();
}

void ProfileManager::applyNext(bool announce)
{
    if (m_order.isEmpty())
        return;
    const int index = m_order.indexOf(m_activeId);
    apply(m_order.at((index + 1) % m_order.size()), announce);
}

void ProfileManager::handleCommand(const QString &command)
{
    auto manager = instance();
    // Surround and Game/Chat need the headset's audio output: wait for the outputs too
    if (HeadsetControl::instance()->devices().isEmpty() || !VirtualSurround::instance()->outputDevicesRead()) {
        manager->m_pendingCommand = command;
        return;
    }
    if (command.compare("next"_L1, Qt::CaseInsensitive) == 0) {
        manager->applyNext(true);
        return;
    }
    for (const QString &id : std::as_const(manager->m_order)) {
        if (id == command || profileGroup(id).readEntry(u"Name"_s, QString()).compare(command, Qt::CaseInsensitive) == 0) {
            manager->apply(id, true);
            return;
        }
    }
}

void ProfileManager::runPendingCommand()
{
    if (!m_pendingCommand.isEmpty() && !HeadsetControl::instance()->devices().isEmpty() && VirtualSurround::instance()->outputDevicesRead())
        handleCommand(std::exchange(m_pendingCommand, QString()));
}

void ProfileManager::watchDevices()
{
    // Any change to what a profile holds may change which profile is active
    for (auto device : HeadsetControl::instance()->devices()) {
        disconnect(device, nullptr, this, nullptr);
        disconnect(device->wheel(), nullptr, this, nullptr);
        disconnect(device->surround(), nullptr, this, nullptr);
        auto later = [this]() {
            m_refreshTimer.start();
        };
        connect(device, &HeadsetControlDevice::lightChanged, this, later);
        connect(device, &HeadsetControlDevice::lightColorChanged, this, later);
        connect(device, &HeadsetControlDevice::sidetoneChanged, this, later);
        connect(device, &HeadsetControlDevice::capabilitiesChanged, this, later);
        connect(device->wheel(), &DeviceWheel::modeChanged, this, later);
        connect(device->surround(), &DeviceSurround::enabledChanged, this, later);
    }
    m_refreshTimer.start();
}

bool ProfileManager::matches(HeadsetControlDevice *device, const QVariantMap &setup) const
{
    const auto caps = device->capabilities();
    if (setup.contains(WheelKey)) {
        const bool gameChat = setup.value(WheelKey).toString() == "game-chat"_L1;
        if (gameChat != (device->wheel()->mode() == DeviceWheel::GameChat))
            return false;
    }
    if (setup.contains(SurroundKey) && setup.value(SurroundKey).toBool() != device->surround()->enabled())
        return false;
    if (setup.contains(LightKey) && (caps.testFlag(HeadsetControlDevice::Light) || caps.testFlag(HeadsetControlDevice::LightColor))) {
        const bool on = setup.value(LightKey).toBool();
        if (on != device->light())
            return false;
        const QColor color(setup.value(LightColorKey).toString());
        if (on && color.isValid() && caps.testFlag(HeadsetControlDevice::LightColor) && color != device->lightColor())
            return false;
    }
    if (setup.contains(SidetoneKey) && caps.testFlag(HeadsetControlDevice::Sidetone) && setup.value(SidetoneKey).toInt() != device->sidetone())
        return false;
    return true;
}

QString ProfileManager::summary(const QVariantMap &setup) const
{
    QStringList parts;
    if (setup.contains(WheelKey))
        parts << (setup.value(WheelKey).toString() == "game-chat"_L1 ? i18nc("@info profile summary", "Game/Chat wheel") : i18nc("@info profile summary", "Volume wheel"));
    if (setup.contains(LightKey))
        parts << (setup.value(LightKey).toBool() ? i18nc("@info profile summary", "Lights on") : i18nc("@info profile summary", "Lights off"));
    if (setup.contains(SurroundKey))
        parts << (setup.value(SurroundKey).toBool() ? i18nc("@info profile summary", "Surround on") : i18nc("@info profile summary", "Surround off"));
    if (setup.contains(SidetoneKey))
        parts << i18nc("@info profile summary", "Sidetone %1", setup.value(SidetoneKey).toInt());
    return parts.join(u" · "_s);
}

void ProfileManager::refresh()
{
    // Active: the first profile every connected headset matches
    const auto devices = HeadsetControl::instance()->devices();
    QString active;
    QVariantList list;
    for (const QString &id : std::as_const(m_order)) {
        const auto group = profileGroup(id);
        const auto setup = readSetup(id);
        bool isActive = !devices.isEmpty() && active.isEmpty();
        for (auto device : devices) {
            if (!isActive)
                break;
            isActive = matches(device, setup);
        }
        if (isActive)
            active = id;
        list.append(QVariantMap{{u"id"_s, id},
                                {u"name"_s, group.readEntry(u"Name"_s, QString())},
                                {u"iconName"_s, group.readEntry(u"Icon"_s, u"bookmarks"_s)},
                                {u"summary"_s, summary(setup)},
                                {u"lightColor"_s, setup.value(LightColorKey).toString()},
                                {u"active"_s, isActive}});
    }
    if (list == m_list && active == m_activeId)
        return;
    m_list = list;
    m_activeId = active;
    Q_EMIT profilesChanged();
}

void ProfileManager::announce(const QString &name) const
{
    Osd::show(u"bookmarks"_s, i18nc("@info osd, %1 is a profile name", "Profile: %1", name));
}
