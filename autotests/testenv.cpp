#include "testenv.h"

#include <QCoreApplication>
#include <QDBusConnectionInterface>
#include <QDeadlineTimer>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QTemporaryDir>

#include <KLocalizedString>
#include <KSharedConfig>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include "headsetcontrol.h"
#include "headsetcontroldevice.h"
#include "headsetkontrolconfig.h"

using namespace Qt::Literals::StringLiterals;

namespace
{
QTemporaryDir *s_root = nullptr;

QString root()
{
    return s_root->path();
}

QString headsetState()
{
    return root() + u"/headset.json"_s;
}

QString audioState()
{
    return root() + u"/audio.json"_s;
}

QJsonObject readJson(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

void writeJson(const QString &path, const QJsonObject &object)
{
    // Replaced in one step, so a fake never reads half a file
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        qFatal("Could not write %s", qPrintable(path));
    file.write(QJsonDocument(object).toJson());
    if (!file.commit())
        qFatal("Could not write %s", qPrintable(path));
}

void prependEnv(const char *name, const QString &value)
{
    const QByteArray old = qgetenv(name);
    qputenv(name, old.isEmpty() ? value.toUtf8() : value.toUtf8() + ':' + old);
}

// Holds the lock the fake pactl and systemctl take, while the test changes their state
class AudioLock
{
public:
    AudioLock()
        : m_fd(::open(QFile::encodeName(audioState() + u".lock"_s).constData(), O_CREAT | O_RDWR | O_CLOEXEC, 0644))
    {
        if (m_fd >= 0)
            ::flock(m_fd, LOCK_EX);
    }
    ~AudioLock()
    {
        if (m_fd >= 0) {
            ::flock(m_fd, LOCK_UN);
            ::close(m_fd);
        }
    }

private:
    int m_fd;
};

void modifyAudio(const std::function<void(QJsonObject &)> &change)
{
    AudioLock lock;
    auto state = readJson(audioState());
    change(state);
    writeJson(audioState(), state);
}

}

bool TestEnv::waitUntil(const std::function<bool()> &done, int ms)
{
    QDeadlineTimer deadline(ms);
    while (!done()) {
        if (deadline.hasExpired())
            return false;
        QTest::qWait(20);
    }
    return true;
}

// ---------------------------------------------------------------------------

namespace
{
// The tests must be on a bus of their own, never the desktop's: calls to the
// portal or systemd there would change the real system
void refuseTheRealBus()
{
    const QString address = qEnvironmentVariable("DBUS_SESSION_BUS_ADDRESS");
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (address.isEmpty() || (!runtime.isEmpty() && address.contains(runtime + u"/bus"_s)) || address.contains(u"/run/user/"_s))
        qFatal("Run the tests with ctest, or dbus-run-session --config-file=autotests/dbus-session.conf: "
               "they must not use your desktop's session bus (%s)",
               qPrintable(address));
}
}

void TestEnv::setUp()
{
    refuseTheRealBus();
    s_root = new QTemporaryDir(QDir::tempPath() + u"/headroom-test-XXXXXX"_s);
    Q_ASSERT(s_root->isValid());

    for (const auto &dir : {u"home"_s, u"config"_s, u"data"_s, u"state"_s, u"cache"_s, u"scratch"_s})
        QDir().mkpath(root() + u'/' + dir);

    // Nothing reaches the real home: config, sound profiles, autostart, PipeWire configs
    qputenv("HOME", (root() + u"/home"_s).toUtf8());
    qputenv("XDG_CONFIG_HOME", configHome().toUtf8());
    qputenv("XDG_DATA_HOME", dataHome().toUtf8());
    qputenv("XDG_STATE_HOME", (root() + u"/state"_s).toUtf8());
    qputenv("XDG_CACHE_HOME", (root() + u"/cache"_s).toUtf8());
    // The notification events (headroom.notifyrc) from the build folder
    prependEnv("XDG_DATA_DIRS", QStringLiteral(HEADROOM_BUILD_SHARE_DIR) + u":/usr/local/share:/usr/share"_s);

    // The fakes come first on PATH: headsetcontrol, pactl, systemctl
    prependEnv("PATH", QStringLiteral(HEADROOM_FAKEBIN_DIR));
    qputenv("HEADROOM_FAKE_HEADSET", headsetState().toUtf8());
    qputenv("HEADROOM_FAKE_AUDIO", audioState().toUtf8());

    // No real input devices: Game/Chat mode must never grab the wheel of a headset
    // that is really plugged in. Only test_wheelinput looks at real ones.
    QDir().mkpath(root() + u"/sysfs-input"_s);
    qputenv("HEADROOM_TEST_SYSFS_INPUT", QFile::encodeName(root() + u"/sysfs-input"_s));
    // A runtime folder of their own: no real PipeWire, PulseAudio or Wayland to reach
    QDir().mkpath(root() + u"/runtime"_s);
    QFile::setPermissions(root() + u"/runtime"_s, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    qputenv("XDG_RUNTIME_DIR", (root() + u"/runtime"_s).toUtf8());
    qunsetenv("PULSE_SERVER");
    qunsetenv("PIPEWIRE_REMOTE");
    qunsetenv("WAYLAND_DISPLAY");
    qunsetenv("DISPLAY");
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QUICK_BACKEND", "software");
    qputenv("QT_QPA_PLATFORMTHEME", "");
    qputenv("NO_AT_BRIDGE", "1");
    qputenv("QT_LINUX_ACCESSIBILITY_ALWAYS_ON", "0");
    qunsetenv("APPIMAGE");
    qunsetenv("HEADROOM_TEST_FLATPAK");
    qunsetenv("HOST_XDG_CONFIG_HOME");

    QCoreApplication::setApplicationName(u"headroom"_s);
    KLocalizedString::setApplicationDomain("headroom");
    QCoreApplication::setOrganizationName(QString());

    FakeHeadset::setDevices({});
    FakeAudio::reset();
}

QString TestEnv::configHome()
{
    return root() + u"/config"_s;
}

QString TestEnv::dataHome()
{
    return root() + u"/data"_s;
}

QString TestEnv::scratch()
{
    return root() + u"/scratch"_s;
}

QString TestEnv::filterChainDir()
{
    return configHome() + u"/pipewire/filter-chain.conf.d"_s;
}

void TestEnv::resetHome()
{
    auto config = HeadsetKontrolConfig::instance();
    const auto groups = config->config()->groupList();
    for (const auto &group : groups)
        config->config()->deleteGroup(group);
    config->setDefaults();
    config->save();
    config->config()->sync();
    config->read();

    QDir(filterChainDir()).removeRecursively();
    QDir(configHome() + u"/autostart"_s).removeRecursively();
    QDir(dataHome() + u"/headroom"_s).removeRecursively();
}

bool TestEnv::haveSessionBus()
{
    return QDBusConnection::sessionBus().isConnected();
}


void TestEnv::stopHeadsets()
{
    FakeHeadset::setMode(u"ok"_s);
    FakeHeadset::setDevices({});
    auto config = HeadsetKontrolConfig::instance();
    config->setExecutablePath(QStringLiteral(HEADROOM_FAKEBIN_DIR) + u"/headsetcontrol"_s);
    HeadsetControl::instance()->refresh();
    waitUntil([]() {
        return HeadsetControl::instance()->devices().isEmpty();
    });
    HeadsetControl::instance()->stop();
    // Let removed devices go
    QTest::qWait(50);
}

HeadsetControlDevice *TestEnv::startHeadsets(int expected)
{
    auto config = HeadsetKontrolConfig::instance();
    config->setExecutablePath(QStringLiteral(HEADROOM_FAKEBIN_DIR) + u"/headsetcontrol"_s);
    config->setUpdateRate(200);
    HeadsetControl::instance()->start();
    if (!waitUntil([expected]() {
            return HeadsetControl::instance()->devices().size() == expected;
        }))
        return nullptr;
    const auto devices = HeadsetControl::instance()->devices();
    return devices.isEmpty() ? nullptr : devices.first();
}

// ---------------------------------------------------------------------------

QJsonObject FakeHeadset::g733(int level, const QString &status)
{
    QJsonObject battery{{u"status"_s, status}, {u"level"_s, level}};
    return QJsonObject{
        {u"status"_s, u"success"_s},
        {u"device"_s, u"Logitech G633/G635/G733/G933/G935"_s},
        {u"vendor"_s, u"Logitech"_s},
        {u"product"_s, u"G733 Gaming Headset"_s},
        {u"id_vendor"_s, u"0xf00b"_s},
        {u"id_product"_s, u"0xa00c"_s},
        {u"capabilities"_s, QJsonArray{u"CAP_SIDETONE"_s, u"CAP_BATTERY_STATUS"_s, u"CAP_LIGHTS"_s, u"CAP_LIGHT_COLOR"_s}},
        {u"battery"_s, battery},
    };
}

QJsonObject FakeHeadset::wired()
{
    return QJsonObject{
        {u"status"_s, u"success"_s},
        {u"device"_s, u"SteelSeries Arctis 1"_s},
        {u"vendor"_s, u"SteelSeries"_s},
        {u"product"_s, u"Arctis 1"_s},
        {u"id_vendor"_s, u"0x1038"_s},
        {u"id_product"_s, u"0x12b3"_s},
        {u"capabilities"_s, QJsonArray{u"CAP_SIDETONE"_s}},
    };
}

void FakeHeadset::setDevices(const QJsonArray &devices)
{
    auto state = readJson(headsetState());
    state[u"devices"_s] = devices;
    if (!state.contains(u"mode"_s))
        state[u"mode"_s] = u"ok"_s;
    writeJson(headsetState(), state);
}

void FakeHeadset::setMode(const QString &mode)
{
    auto state = readJson(headsetState());
    state[u"mode"_s] = mode;
    writeJson(headsetState(), state);
}

QList<QStringList> FakeHeadset::log()
{
    QList<QStringList> runs;
    QFile file(headsetState() + u".log"_s);
    if (!file.open(QIODevice::ReadOnly))
        return runs;
    while (!file.atEnd()) {
        const auto array = QJsonDocument::fromJson(file.readLine()).array();
        QStringList run;
        for (const auto &value : array)
            run.append(value.toString());
        runs.append(run);
    }
    return runs;
}

void FakeHeadset::clearLog()
{
    QFile::remove(headsetState() + u".log"_s);
}

QStringList FakeHeadset::loggedArguments()
{
    QStringList all;
    for (const auto &run : log())
        all += run;
    return all;
}

// ---------------------------------------------------------------------------

void FakeAudio::reset()
{
    QJsonObject headset{
        {u"index"_s, 50},
        {u"name"_s, QString::fromLatin1(HeadsetSink)},
        {u"description"_s, u"G733 Gaming Headset Analog Stereo"_s},
        {u"properties"_s, QJsonObject{{u"device.vendor.id"_s, u"0xf00b"_s}, {u"device.product.id"_s, u"0xa00c"_s}}},
    };
    QJsonObject speakers{
        {u"index"_s, 51},
        {u"name"_s, QString::fromLatin1(SpeakerSink)},
        {u"description"_s, u"Built-in Audio Analog Stereo"_s},
        {u"properties"_s, QJsonObject{{u"device.vendor.id"_s, u"0x8086"_s}, {u"device.product.id"_s, u"0xa0c8"_s}}},
    };
    write(QJsonObject{
        {u"default"_s, QString::fromLatin1(SpeakerSink)},
        {u"sinks"_s, QJsonArray{headset, speakers}},
        {u"inputs"_s, QJsonArray{}},
        {u"next"_s, 100},
        {u"log"_s, QJsonArray{}},
    });
}

QJsonObject FakeAudio::state()
{
    return readJson(audioState());
}

void FakeAudio::write(const QJsonObject &state)
{
    AudioLock lock;
    writeJson(audioState(), state);
}

QString FakeAudio::defaultSink()
{
    return state().value(u"default"_s).toString();
}

void FakeAudio::setDefaultSink(const QString &sink)
{
    modifyAudio([&](QJsonObject &s) {
        s[u"default"_s] = sink;
    });
}

bool FakeAudio::hasSink(const QString &name)
{
    const auto sinks = state().value(u"sinks"_s).toArray();
    for (const auto &sink : sinks) {
        if (sink.toObject().value(u"name"_s).toString() == name)
            return true;
    }
    return false;
}

QString FakeAudio::sinkName(int index)
{
    const auto sinks = state().value(u"sinks"_s).toArray();
    for (const auto &sink : sinks) {
        if (sink.toObject().value(u"index"_s).toInt() == index)
            return sink.toObject().value(u"name"_s).toString();
    }
    return QString();
}

int FakeAudio::addStream(const QString &appName, const QString &binary, const QString &sink)
{
    int index = -1;
    modifyAudio([&](QJsonObject &s) {
        int sinkIndex = -1;
        for (const auto &value : s.value(u"sinks"_s).toArray()) {
            if (value.toObject().value(u"name"_s).toString() == sink)
                sinkIndex = value.toObject().value(u"index"_s).toInt();
        }
        index = s.value(u"next"_s).toInt();
        s[u"next"_s] = index + 1;
        auto inputs = s.value(u"inputs"_s).toArray();
        inputs.append(QJsonObject{
            {u"index"_s, index},
            {u"sink"_s, sinkIndex},
            {u"volume"_s, 100},
            {u"properties"_s,
             QJsonObject{{u"application.name"_s, appName}, {u"application.process.binary"_s, binary}, {u"node.name"_s, QString(binary + u"-stream"_s)}}},
        });
        s[u"inputs"_s] = inputs;
    });
    return index;
}

void FakeAudio::removeStream(int index)
{
    modifyAudio([&](QJsonObject &s) {
        QJsonArray kept;
        for (const auto &value : s.value(u"inputs"_s).toArray()) {
            if (value.toObject().value(u"index"_s).toInt() != index)
                kept.append(value);
        }
        s[u"inputs"_s] = kept;
    });
}

QString FakeAudio::streamSink(int index)
{
    for (const auto &value : state().value(u"inputs"_s).toArray()) {
        if (value.toObject().value(u"index"_s).toInt() == index)
            return sinkName(value.toObject().value(u"sink"_s).toInt());
    }
    return QString();
}

int FakeAudio::streamVolume(const QString &nodeName)
{
    for (const auto &value : state().value(u"inputs"_s).toArray()) {
        const auto input = value.toObject();
        if (input.value(u"properties"_s).toObject().value(u"node.name"_s).toString() == nodeName)
            return input.value(u"volume"_s).toInt();
    }
    return -1;
}

QString FakeAudio::streamSinkByNodeName(const QString &nodeName)
{
    for (const auto &value : state().value(u"inputs"_s).toArray()) {
        const auto input = value.toObject();
        if (input.value(u"properties"_s).toObject().value(u"node.name"_s).toString() == nodeName)
            return sinkName(input.value(u"sink"_s).toInt());
    }
    return QString();
}

void FakeAudio::setFailRestart(bool fail)
{
    modifyAudio([&](QJsonObject &s) {
        s[u"fail_restart"_s] = fail;
    });
}

void FakeAudio::setCrashRestart(bool crash)
{
    modifyAudio([&](QJsonObject &s) {
        s[u"crash_restart"_s] = crash;
    });
}

int FakeAudio::restarts()
{
    return state().value(u"restarts"_s).toInt();
}

QList<QStringList> FakeAudio::log()
{
    QList<QStringList> runs;
    for (const auto &value : state().value(u"log"_s).toArray()) {
        QStringList run;
        for (const auto &arg : value.toArray())
            run.append(arg.toString());
        runs.append(run);
    }
    return runs;
}

void FakeAudio::clearLog()
{
    modifyAudio([](QJsonObject &s) {
        s[u"log"_s] = QJsonArray{};
    });
}

// ---------------------------------------------------------------------------

DBusService::DBusService(const QString &service, const QString &path, Reply reply)
    : m_service(service)
    , m_path(path)
    , m_reply(std::move(reply))
{
    auto bus = QDBusConnection::sessionBus();
    m_registered = bus.registerService(service) && bus.registerVirtualObject(path, this, QDBusConnection::SubPath);
}

DBusService::~DBusService()
{
    auto bus = QDBusConnection::sessionBus();
    bus.unregisterObject(m_path);
    bus.unregisterService(m_service);
}

bool DBusService::isRegistered() const
{
    return m_registered;
}

QList<QDBusMessage> DBusService::calls() const
{
    return m_calls;
}

QList<QDBusMessage> DBusService::calls(const QString &method) const
{
    QList<QDBusMessage> matching;
    for (const auto &call : m_calls) {
        if (call.member() == method)
            matching.append(call);
    }
    return matching;
}

void DBusService::clear()
{
    m_calls.clear();
}

void DBusService::setReply(Reply reply)
{
    m_reply = std::move(reply);
}

QString DBusService::introspect(const QString &) const
{
    return QString();
}

bool DBusService::handleMessage(const QDBusMessage &message, const QDBusConnection &connection)
{
    if (message.interface() == "org.freedesktop.DBus.Introspectable"_L1 || message.interface() == "org.freedesktop.DBus.Properties"_L1)
        return false;
    m_calls.append(message);
    if (message.isReplyRequired()) {
        const QDBusMessage reply = m_reply ? m_reply(message) : message.createReply();
        connection.send(reply);
    }
    return true;
}

DBusService *makeNotificationServer()
{
    auto server = new DBusService(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, [](const QDBusMessage &call) {
        static uint id = 0;
        if (call.member() == "Notify"_L1)
            return call.createReply(QVariant::fromValue(++id));
        if (call.member() == "GetCapabilities"_L1)
            return call.createReply(QStringList{u"body"_s, u"icon-static"_s, u"actions"_s});
        if (call.member() == "GetServerInformation"_L1)
            return call.createReply(QVariantList{u"test"_s, u"headroom"_s, u"1.0"_s, u"1.2"_s});
        return call.createReply();
    });
    return server;
}

DBusService *makePlasmaOsd()
{
    return new DBusService(u"org.kde.plasmashell"_s, u"/org/kde/osdService"_s);
}
