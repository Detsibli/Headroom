#include "devicesurround.h"
#include "devicewheel.h"

#include <QFile>
#include <QRegularExpression>

#include <KLocalizedString>

#include "headsetcontroldevice.h"
#include "headsetkontrolconfig.h"
#include "virtualsurround.h"

using namespace Qt::Literals::StringLiterals;

DeviceSurround::DeviceSurround(HeadsetControlDevice *device)
    : QObject{device}
    , m_device{device}
{
    connect(m_device, &HeadsetControlDevice::vendorIdChanged, this, &DeviceSurround::onIdsChanged);
    connect(m_device, &HeadsetControlDevice::productIdChanged, this, &DeviceSurround::onIdsChanged);
    connect(m_device, &HeadsetControlDevice::productChanged, this, &DeviceSurround::surroundNameChanged);

    // The headset's audio output can come and go (dongle unplugged, headset off)
    connect(VirtualSurround::instance(), &VirtualSurround::outputDevicesChanged, this, [this]() {
        const QString detected = detectedOutput();
        if (detected == m_lastDetectedOutput)
            return;
        m_lastDetectedOutput = detected;
        Q_EMIT detectedOutputChanged();
        tryMigrateLegacy();
    });
}

bool DeviceSurround::enabled() const
{
    return !key().isEmpty() && QFile::exists(configPath());
}

QString DeviceSurround::profile() const
{
    return readSetting(u"SurroundProfile"_s, QString()).toString();
}

void DeviceSurround::setProfile(const QString &profile)
{
    if (this->profile() == profile)
        return;
    writeSetting(u"SurroundProfile"_s, profile);
    Q_EMIT profileChanged();
    if (enabled())
        apply();
}

QString DeviceSurround::outputDevice() const
{
    return readSetting(u"SurroundOutputDevice"_s, QString()).toString();
}

void DeviceSurround::setOutputDevice(const QString &outputDevice)
{
    if (this->outputDevice() == outputDevice)
        return;
    writeSetting(u"SurroundOutputDevice"_s, outputDevice);
    Q_EMIT outputDeviceChanged();
    if (enabled())
        apply();
}

bool DeviceSurround::makeDefault() const
{
    return readSetting(u"SurroundMakeDefault"_s, true).toBool();
}

void DeviceSurround::setMakeDefault(bool makeDefault)
{
    if (this->makeDefault() == makeDefault)
        return;
    writeSetting(u"SurroundMakeDefault"_s, makeDefault);
    Q_EMIT makeDefaultChanged();
    if (enabled() && makeDefault && mayChangeDefault())
        VirtualSurround::instance()->setDefaultSink(sinkName(), 1);
}

QString DeviceSurround::detectedOutput() const
{
    return VirtualSurround::instance()->findSinkFor(m_device->vendorId(), m_device->productId());
}

QString DeviceSurround::detectedOutputName() const
{
    const QString sink = detectedOutput();
    return sink.isEmpty() ? QString() : VirtualSurround::instance()->sinkDescription(sink);
}

QString DeviceSurround::surroundName() const
{
    const QString name = m_device->product().isEmpty() ? m_device->device() : m_device->product();
    return i18nc("@item audio output name, %1 is the headset", "%1 Virtual Surround", name);
}

void DeviceSurround::setEnabled(bool enable)
{
    if (enable == enabled())
        return;

    if (enable)
        apply();
    else
        remove();
}

QString DeviceSurround::key() const
{
    // "0x046d" + "0x0b1f" -> "046d-0b1f"
    auto clean = [](QString id) {
        id.remove(QRegularExpression(u"^0x"_s));
        id.remove(QRegularExpression(u"[^0-9A-Za-z]"_s));
        return id.toLower();
    };
    const QString vendor = clean(m_device->vendorId());
    const QString product = clean(m_device->productId());
    if (vendor.isEmpty() || product.isEmpty())
        return QString();
    return vendor + u"-"_s + product;
}

QString DeviceSurround::configPath() const
{
    return VirtualSurround::instance()->configFolder() + u"/headroom-surround-%1.conf"_s.arg(key());
}

QString DeviceSurround::sinkName() const
{
    // Audio node names keep the old prefix, so apps remember the outputs they were set to
    return u"effect_input.headsetkontrol-surround-%1"_s.arg(key());
}

QString DeviceSurround::outputNodeName() const
{
    return u"effect_output.headsetkontrol-surround-%1"_s.arg(key());
}

QString DeviceSurround::target() const
{
    const QString chosen = outputDevice();
    return chosen.isEmpty() ? detectedOutput() : chosen;
}

void DeviceSurround::apply()
{
    auto surround = VirtualSurround::instance();

    if (key().isEmpty()) {
        Q_EMIT errorOccurred(i18nc("@info", "This headset has no USB IDs yet. Wait for it to be detected, then try again."));
        Q_EMIT enabledChanged();
        return;
    }

    const QString output = target();
    if (output.isEmpty()) {
        Q_EMIT errorOccurred(i18nc("@info", "Could not find this headset's audio output. Choose it under \"Play through\"."));
        Q_EMIT enabledChanged();
        return;
    }

    QString error;
    const QString hrirPath = surround->resolveProfilePath(profile(), &error);
    if (hrirPath.isEmpty() || !surround->writeSurroundConfig(configPath(), hrirPath, sinkName(), outputNodeName(), surroundName(), output, &error)) {
        Q_EMIT errorOccurred(error);
        Q_EMIT enabledChanged();
        return;
    }
    Q_EMIT enabledChanged();

    surround->requestRestart(guarded(this, [this](bool ok) {
        if (!ok)
            return;
        if (makeDefault() && mayChangeDefault()) {
            VirtualSurround::instance()->setDefaultSink(sinkName(), 10, guarded(this, [this](bool ok) {
                if (ok)
                    Q_EMIT infoMessage(i18nc("@info", "Virtual surround is on and \"%1\" is now your default output.", surroundName()));
                else
                    Q_EMIT errorOccurred(i18nc("@info", "Virtual surround is on, but \"%1\" could not be made the default output.", surroundName()));
            }));
        } else {
            Q_EMIT infoMessage(i18nc("@info", "Virtual surround is on. Choose \"%1\" as the output in your game or app.", surroundName()));
        }
    }));
}

void DeviceSurround::remove()
{
    if (!QFile::remove(configPath())) {
        Q_EMIT errorOccurred(i18nc("@info", "Could not remove %1.", configPath()));
        Q_EMIT enabledChanged();
        return;
    }
    Q_EMIT enabledChanged();

    const QString output = target();
    VirtualSurround::instance()->requestRestart(guarded(this, [this, output](bool ok) {
        if (!ok)
            return;
        // If the surround output was the default, hand it back to the headset itself
        if (makeDefault() && mayChangeDefault() && !output.isEmpty())
            VirtualSurround::instance()->setDefaultSink(output, 1);
        Q_EMIT infoMessage(i18nc("@info", "Virtual surround is off for this headset."));
    }));
}

bool DeviceSurround::mayChangeDefault() const
{
    return m_device->wheel()->mode() != DeviceWheel::GameChat;
}

void DeviceSurround::onIdsChanged()
{
    if (key().isEmpty())
        return;

    m_lastDetectedOutput = detectedOutput();
    Q_EMIT enabledChanged();
    Q_EMIT profileChanged();
    Q_EMIT outputDeviceChanged();
    Q_EMIT makeDefaultChanged();
    Q_EMIT detectedOutputChanged();
    Q_EMIT surroundNameChanged();

    // Earlier versions had one shared surround output. Move it to the
    // first headset that shows up, keeping its profile.
    tryMigrateLegacy();
}

void DeviceSurround::tryMigrateLegacy()
{
    // Wait until this headset's audio output is known, so it can be enabled
    if (key().isEmpty() || enabled() || target().isEmpty())
        return;

    QString legacyProfile;
    bool legacyMakeDefault = true;
    if (VirtualSurround::instance()->takeLegacySettings(&legacyProfile, &legacyMakeDefault)) {
        writeSetting(u"SurroundProfile"_s, legacyProfile);
        writeSetting(u"SurroundMakeDefault"_s, legacyMakeDefault);
        Q_EMIT profileChanged();
        Q_EMIT makeDefaultChanged();
        apply();
    }
}

QVariant DeviceSurround::readSetting(const QString &name, const QVariant &defaultValue) const
{
    auto group = HeadsetKontrolConfig::instance()->config()->group(m_device->vendorId()).group(m_device->productId());
    return group.readEntry(name, defaultValue);
}

void DeviceSurround::writeSetting(const QString &name, const QVariant &value)
{
    auto group = HeadsetKontrolConfig::instance()->config()->group(m_device->vendorId()).group(m_device->productId());
    group.writeEntry(name, value);
}
