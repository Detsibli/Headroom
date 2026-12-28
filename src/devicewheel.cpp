#include "devicewheel.h"
#include "osd.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTimer>

#include <KLocalizedString>

#include "devicesurround.h"
#include "headsetcontrol.h"
#include "headsetcontroldevice.h"
#include "headsetkontrolconfig.h"
#include "virtualsurround.h"
#include "wheelinput.h"

using namespace Qt::Literals::StringLiterals;

namespace
{
// Wheel clicks from the middle to either end
constexpr int Steps = 10;

QString spaQuote(const QString &value)
{
    QString escaped = value;
    escaped.replace(u"\\"_s, u"\\\\"_s);
    escaped.replace(u"\""_s, u"\\\""_s);
    return u"\""_s + escaped + u"\""_s;
}

QString pendingCommand;
}

DeviceWheel::DeviceWheel(HeadsetControlDevice *device)
    : QObject{device}
    , m_device{device}
    , m_input{new WheelInput(this)}
{
    connect(m_device, &HeadsetControlDevice::vendorIdChanged, this, &DeviceWheel::onIdsChanged);
    connect(m_device, &HeadsetControlDevice::productIdChanged, this, &DeviceWheel::onIdsChanged);
    connect(m_device, &HeadsetControlDevice::productChanged, this, &DeviceWheel::namesChanged);

    // A headset's IDs arrive before it joins the list of headsets, so a waiting
    // command runs again once it has
    connect(HeadsetControl::instance(), &HeadsetControl::devicesChanged, this, &DeviceWheel::runPendingCommand);

    connect(m_input, &WheelInput::stepped, this, &DeviceWheel::onStepped);
    connect(m_input, &WheelInput::stateChanged, this, &DeviceWheel::inputStateChanged);

    // Game follows virtual surround, and both follow the headset's output
    auto surround = m_device->surround();
    connect(surround, &DeviceSurround::enabledChanged, this, [this]() {
        // Surround turned on (with "make it the default") while Game is the default: send Game through it
        const bool on = m_device->surround()->enabled();
        if (on && !m_surroundWasOn && m_device->surround()->makeDefault() && mode() == GameChat && !key().isEmpty())
            setGameSurround(true);
        m_surroundWasOn = on;
        onRoutingChanged();
    });
    connect(surround, &DeviceSurround::outputDeviceChanged, this, &DeviceWheel::onRoutingChanged);
    connect(surround, &DeviceSurround::detectedOutputChanged, this, &DeviceWheel::onRoutingChanged);
}

DeviceWheel::Mode DeviceWheel::mode() const
{
    return readSetting(u"WheelMode"_s, u"volume"_s).toString() == "game-chat"_L1 ? GameChat : Volume;
}

void DeviceWheel::setMode(Mode mode)
{
    if (this->mode() == mode)
        return;

    if (mode == GameChat) {
        if (key().isEmpty()) {
            Q_EMIT errorOccurred(i18nc("@info", "This headset has no USB IDs yet. Wait for it to be detected, then try again."));
            Q_EMIT modeChanged();
            return;
        }
        if (m_device->surround()->target().isEmpty()) {
            Q_EMIT errorOccurred(i18nc("@info", "Could not find this headset's audio output. Turn the headset on, then try again."));
            Q_EMIT modeChanged();
            return;
        }
    }

    writeSetting(u"WheelMode"_s, mode == GameChat ? u"game-chat"_s : u"volume"_s);
    Q_EMIT modeChanged();

    if (mode == GameChat) {
        rememberDefaultSink();
        m_input->setIds(key().section(u'-', 0, 0), key().section(u'-', 1, 1));
        m_input->setGrabbed(true);
        writeOutputs(true);
    } else {
        m_input->setGrabbed(false);
        removeOutputs();
    }
}

void DeviceWheel::toggleMode()
{
    setMode(mode() == GameChat ? Volume : GameChat);
}

bool DeviceWheel::busy() const
{
    return m_busy > 0;
}

int DeviceWheel::balance() const
{
    return std::clamp(readSetting(u"WheelBalance"_s, 0).toInt(), -Steps, Steps);
}

void DeviceWheel::setBalance(int balance)
{
    balance = std::clamp(balance, -Steps, Steps);
    if (this->balance() == balance)
        return;
    writeSetting(u"WheelBalance"_s, balance);
    Q_EMIT balanceChanged();
    if (mode() == GameChat)
        applyBalance();
}

int DeviceWheel::steps() const
{
    return Steps;
}

int DeviceWheel::gameVolume() const
{
    const int b = balance();
    return b >= 0 ? 100 : 100 * (Steps + b) / Steps;
}

int DeviceWheel::chatVolume() const
{
    const int b = balance();
    return b <= 0 ? 100 : 100 * (Steps - b) / Steps;
}

bool DeviceWheel::showOsd() const
{
    return readSetting(u"WheelShowOsd"_s, true).toBool();
}

void DeviceWheel::setShowOsd(bool show)
{
    if (showOsd() == show)
        return;
    writeSetting(u"WheelShowOsd"_s, show);
    Q_EMIT showOsdChanged();
}

bool DeviceWheel::gameSurround() const
{
    return readSetting(u"WheelGameSurround"_s, true).toBool();
}

void DeviceWheel::setGameSurround(bool gameSurround)
{
    if (this->gameSurround() == gameSurround)
        return;
    writeSetting(u"WheelGameSurround"_s, gameSurround);
    Q_EMIT gameSurroundChanged();
    if (mode() == GameChat)
        writeOutputs(false);
}

QString DeviceWheel::gameName() const
{
    const QString name = m_device->product().isEmpty() ? m_device->device() : m_device->product();
    return i18nc("@item audio output name, %1 is the headset", "%1 Game", name);
}

QString DeviceWheel::chatName() const
{
    const QString name = m_device->product().isEmpty() ? m_device->device() : m_device->product();
    return i18nc("@item audio output name, %1 is the headset", "%1 Chat", name);
}

DeviceWheel::InputState DeviceWheel::inputState() const
{
    return static_cast<InputState>(m_input->state());
}

QString DeviceWheel::permissionCommand() const
{
    const QString vendor = key().section(u'-', 0, 0);
    const QString product = key().section(u'-', 1, 1);
    if (vendor.isEmpty() || product.isEmpty())
        return QString();
    return u"echo 'SUBSYSTEM==\"input\", KERNEL==\"event*\", ATTRS{idVendor}==\"%1\", ATTRS{idProduct}==\"%2\", TAG+=\"uaccess\"'"
           " | sudo tee /etc/udev/rules.d/70-headroom-wheel-%1-%2.rules"
           " && sudo udevadm control --reload"
           " && sudo udevadm trigger --subsystem-match=input --action=change"_s.arg(vendor, product);
}

QString DeviceWheel::key() const
{
    return m_device->surround()->key();
}

QString DeviceWheel::configPath() const
{
    return VirtualSurround::instance()->configFolder() + u"/headroom-gamechat-%1.conf"_s.arg(key());
}

QString DeviceWheel::gameSinkName() const
{
    // Audio node names keep the old prefix, so apps remember the outputs they were set to
    return u"headsetkontrol-game-%1"_s.arg(key());
}

QString DeviceWheel::chatSinkName() const
{
    return u"headsetkontrol-chat-%1"_s.arg(key());
}

QString DeviceWheel::gameOutputName() const
{
    return gameSinkName() + u"-output"_s;
}

QString DeviceWheel::chatOutputName() const
{
    return chatSinkName() + u"-output"_s;
}

QString DeviceWheel::buildConfig(const QString &headsetOutput, const QString &gameTarget, bool surround) const
{
    // Game takes 7.1 when it plays into virtual surround, so games still send every channel
    const QString gamePosition = surround ? u"[ FL FR FC LFE RL RR SL SR ]"_s : u"[ FL FR ]"_s;
    const int gameChannels = surround ? 8 : 2;

    auto loopback = [](const QString &description, const QString &sink, const QString &output, const QString &target, int channels, const QString &position) {
        QString c;
        c += u"    { name = libpipewire-module-loopback\n"_s;
        c += u"        flags = [ nofail ]\n"_s;
        c += u"        args = {\n"_s;
        c += u"            node.description = %1\n"_s.arg(spaQuote(description));
        c += u"            media.name       = %1\n"_s.arg(spaQuote(description));
        c += u"            capture.props = {\n"_s;
        c += u"                node.name      = %1\n"_s.arg(spaQuote(sink));
        c += u"                media.class    = Audio/Sink\n"_s;
        c += u"                audio.channels = %1\n"_s.arg(channels);
        c += u"                audio.position = %1\n"_s.arg(position);
        c += u"            }\n"_s;
        c += u"            playback.props = {\n"_s;
        c += u"                node.name          = %1\n"_s.arg(spaQuote(output));
        c += u"                node.passive       = true\n"_s;
        // If the headset is off, wait for it rather than play somewhere else
        c += u"                node.dont-fallback = true\n"_s;
        c += u"                audio.channels     = %1\n"_s.arg(channels);
        c += u"                audio.position     = %1\n"_s.arg(position);
        c += u"                target.object      = %1\n"_s.arg(spaQuote(target));
        c += u"            }\n"_s;
        c += u"        }\n"_s;
        c += u"    }\n"_s;
        return c;
    };

    QString config;
    config += u"# Written by Headroom. Set this headset's volume wheel back to \"Volume\" in the app to remove it.\n"_s;
    config += u"context.modules = [\n"_s;
    config += loopback(gameName(), gameSinkName(), gameOutputName(), gameTarget, gameChannels, gamePosition);
    config += loopback(chatName(), chatSinkName(), chatOutputName(), headsetOutput, 2, u"[ FL FR ]"_s);
    config += u"]\n"_s;
    return config;
}

void DeviceWheel::onIdsChanged()
{
    if (key().isEmpty())
        return;

    Q_EMIT modeChanged();
    Q_EMIT balanceChanged();
    Q_EMIT showOsdChanged();
    Q_EMIT gameSurroundChanged();
    Q_EMIT namesChanged();
    m_surroundWasOn = m_device->surround()->enabled();

    m_input->setIds(key().section(u'-', 0, 0), key().section(u'-', 1, 1));

    if (mode() == GameChat) {
        m_input->setGrabbed(true);
        writeOutputs(false);
    }

    runPendingCommand();
}

void DeviceWheel::onRoutingChanged()
{
    if (mode() == GameChat && !key().isEmpty())
        writeOutputs(false);
    runPendingCommand();
}

void DeviceWheel::runPendingCommand()
{
    // A wheel command given before this headset and its audio output were found
    if (!pendingCommand.isEmpty() && !key().isEmpty() && !m_device->surround()->target().isEmpty())
        handleCommand(std::exchange(pendingCommand, QString()));
}

void DeviceWheel::onStepped(int delta)
{
    // One flick of the wheel sends several steps at once, which used to carry
    // the balance straight past the middle. A turn now stops there, at both
    // full volume; pausing a moment and turning again goes on past it.
    constexpr int holdMs = 400;
    const int direction = delta > 0 ? 1 : -1;
    if (m_middleHold.isValid() && m_middleHoldDirection == direction && m_middleHold.elapsed() < holdMs) {
        // Still the same turn: stay in the middle, and keep holding while it lasts
        m_middleHold.restart();
        showBalanceOsd();
        return;
    }
    m_middleHold.invalidate();

    const int from = balance();
    int to = from + delta;
    if (from != 0 && (to == 0 || (from > 0) != (to > 0))) {
        to = 0;
        m_middleHold.start();
        m_middleHoldDirection = direction;
    }
    setBalance(to);
    showBalanceOsd();
}

void DeviceWheel::writeOutputs(bool switching)
{
    auto surround = m_device->surround();
    const QString headsetOutput = surround->target();
    if (headsetOutput.isEmpty()) {
        // The headset is off. Its outputs stay as they were and wait for it.
        return;
    }

    const bool throughSurround = surround->enabled() && gameSurround();
    const QString gameTarget = throughSurround ? surround->sinkName() : headsetOutput;
    const QByteArray config = buildConfig(headsetOutput, gameTarget, throughSurround).toUtf8();

    // Busy until it's the default, so a quick switch back waits for this message
    auto makeDefault = [this]() {
        setBusy(true);
        VirtualSurround::instance()->setDefaultSink(gameSinkName(), 10, guarded(this, [this](bool ok) {
            setBusy(false);
            if (ok)
                Q_EMIT infoMessage(i18nc("@info", "The wheel is now a Game/Chat dial. Set your voice chat app's output to \"%1\".", chatName()));
            else
                Q_EMIT errorOccurred(i18nc("@info", "The wheel is now a Game/Chat dial, but \"%1\" could not be made the default output.", gameName()));
        }));
    };

    QFile file(configPath());
    if (file.open(QIODevice::ReadOnly) && file.readAll() == config) {
        file.close();
        applyBalance(10);
        if (switching)
            makeDefault();
        return;
    }
    file.close();

    // The folder isn't there until something (surround, or this) puts a config in it
    QDir().mkpath(QFileInfo(configPath()).absolutePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(config) != config.size()) {
        Q_EMIT errorOccurred(i18nc("@info", "Could not write %1: %2", configPath(), file.errorString()));
        return;
    }
    file.close();

    m_gameIndex = m_chatIndex = -1;
    setBusy(true);
    VirtualSurround::instance()->requestRestart(guarded(this, [this, switching, makeDefault](bool ok) {
        setBusy(false);
        if (!ok)
            return;
        // The new outputs take a moment to show up
        applyBalance(20);
        if (switching)
            makeDefault();
    }));
}

void DeviceWheel::removeOutputs()
{
    if (QFile::exists(configPath()) && !QFile::remove(configPath())) {
        Q_EMIT errorOccurred(i18nc("@info", "Could not remove %1.", configPath()));
        return;
    }
    m_gameIndex = m_chatIndex = -1;

    // Hand the default output back from Game to what it was before. If that is
    // gone, use the headset (or its surround output, if that is meant to be the default).
    auto surround = m_device->surround();
    const QString previous = readSetting(u"WheelPreviousDefault"_s, QString()).toString();
    const QString fallback = surround->enabled() && surround->makeDefault() ? surround->sinkName() : surround->target();

    setBusy(true);
    VirtualSurround::instance()->requestRestart(guarded(this, [this, previous, fallback](bool ok) {
        setBusy(false);
        if (!ok)
            return;
        auto useFallback = [fallback]() {
            if (!fallback.isEmpty())
                VirtualSurround::instance()->setDefaultSink(fallback, 10);
        };
        if (previous.isEmpty()) {
            useFallback();
        } else {
            VirtualSurround::instance()->setDefaultSink(previous, 10, [useFallback](bool ok) {
                if (!ok)
                    useFallback();
            });
        }
        Q_EMIT infoMessage(i18nc("@info", "The wheel controls the volume again."));
    }));
}

void DeviceWheel::rememberDefaultSink()
{
    QProcess process;
    process.start(u"pactl"_s, {u"get-default-sink"_s});
    if (!process.waitForFinished(2000) || process.exitCode() != 0)
        return;
    QString sink = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    if (sink.isEmpty() || sink.startsWith(u"headsetkontrol-game-"_s))
        return;
    // Surround that was just turned on (a profile does that first) becomes the
    // default only once PipeWire has restarted: until then the headset still is
    auto surround = m_device->surround();
    if (surround->enabled() && surround->makeDefault() && sink == surround->target())
        sink = surround->sinkName();
    writeSetting(u"WheelPreviousDefault"_s, sink);

    // Game takes over as the default, so it plays where the default did: through surround or not
    const bool wasSurround = sink == surround->sinkName();
    if (gameSurround() != wasSurround) {
        writeSetting(u"WheelGameSurround"_s, wasSurround);
        Q_EMIT gameSurroundChanged();
    }
}

void DeviceWheel::applyBalance(int attempts)
{
    if (m_applying) {
        m_applyAgain = true;
        return;
    }
    m_applying = true;

    if (m_gameIndex >= 0 && m_chatIndex >= 0) {
        setVolumes(attempts, true);
        return;
    }

    // Find the Game and Chat streams that play into the headset
    auto process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process, attempts](int exitCode, QProcess::ExitStatus status) {
        process->deleteLater();
        if (status == QProcess::NormalExit && exitCode == 0) {
            const auto inputs = QJsonDocument::fromJson(process->readAllStandardOutput()).array();
            for (const auto &value : inputs) {
                const auto input = value.toObject();
                const QString name = input.value(u"properties"_s).toObject().value(u"node.name"_s).toString();
                if (name == gameOutputName())
                    m_gameIndex = input.value(u"index"_s).toInt(-1);
                else if (name == chatOutputName())
                    m_chatIndex = input.value(u"index"_s).toInt(-1);
            }
        }

        if (m_gameIndex < 0 || m_chatIndex < 0) {
            m_applying = false;
            if (attempts > 1)
                QTimer::singleShot(300, this, [this, attempts]() {
                    applyBalance(attempts - 1);
                });
            else if (std::exchange(m_applyAgain, false))
                applyBalance();
            return;
        }
        setVolumes(attempts, false);
    });
    process->start(u"pactl"_s, {u"-f"_s, u"json"_s, u"list"_s, u"sink-inputs"_s});
}

void DeviceWheel::setVolumes(int attempts, bool cached)
{
    const QString command = u"pactl set-sink-input-volume %1 %2% && pactl set-sink-input-volume %3 %4%"_s.arg(m_gameIndex)
                                .arg(gameVolume())
                                .arg(m_chatIndex)
                                .arg(chatVolume());

    auto process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process, attempts, cached](int exitCode, QProcess::ExitStatus status) {
        process->deleteLater();
        m_applying = false;

        if (status != QProcess::NormalExit || exitCode != 0) {
            // The streams were made again (PipeWire restarted, headset replugged)
            m_gameIndex = m_chatIndex = -1;
            if (cached) {
                // Look them up again right away
                applyBalance(attempts);
                return;
            }
            if (attempts > 1) {
                QTimer::singleShot(300, this, [this, attempts]() {
                    applyBalance(attempts - 1);
                });
                return;
            }
        }

        if (std::exchange(m_applyAgain, false))
            applyBalance();
    });
    process->start(u"sh"_s, {u"-c"_s, command});
}

void DeviceWheel::showBalanceOsd()
{
    if (!showOsd())
        return;

    const QString text = i18nc("@info osd, %1 and %2 are volume percentages", "Game %1% · Chat %2%", gameVolume(), chatVolume());
    // The bar runs from all Chat (left) to all Game (right)
    const int percent = 100 * (balance() + Steps) / (2 * Steps);

    Osd::show(u"audio-headset"_s, text, percent);
}

void DeviceWheel::setBusy(bool busy)
{
    const bool was = this->busy();
    m_busy += busy ? 1 : -1;
    if (was != this->busy())
        Q_EMIT busyChanged();
}

void DeviceWheel::handleCommand(const QString &command)
{
    const auto devices = HeadsetControl::instance()->devices();

    HeadsetControlDevice *device = nullptr;
    const auto primary = HeadsetKontrolConfig::instance()->primary();
    if (primary.size() >= 2)
        device = HeadsetControl::instance()->getDevice(primary.at(0), primary.at(1));
    if (!device && !devices.isEmpty())
        device = devices.first();

    if (!device || device->vendorId().isEmpty() || device->surround()->target().isEmpty()) {
        pendingCommand = command;
        return;
    }

    auto wheel = device->wheel();
    if (command == "toggle"_L1)
        wheel->toggleMode();
    else if (command == "game-chat"_L1)
        wheel->setMode(GameChat);
    else if (command == "volume"_L1)
        wheel->setMode(Volume);
}

QVariant DeviceWheel::readSetting(const QString &name, const QVariant &defaultValue) const
{
    auto group = HeadsetKontrolConfig::instance()->config()->group(m_device->vendorId()).group(m_device->productId());
    return group.readEntry(name, defaultValue);
}

void DeviceWheel::writeSetting(const QString &name, const QVariant &value)
{
    auto group = HeadsetKontrolConfig::instance()->config()->group(m_device->vendorId()).group(m_device->productId());
    group.writeEntry(name, value);
}
