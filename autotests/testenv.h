#pragma once

// Shared set-up for Headroom's tests: a private home, the fakes on PATH
// (fakes/fakeheadset.py as headsetcontrol, fakes/fakeaudio.py as pactl and
// systemctl), and D-Bus services the tests answer for themselves.

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVirtualObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QtTest>

// The fakes are separate programs: on a busy machine (or CI runner, or with
// ctest -j) they answer slowly. Waits give up after 20 s instead of 5; a wait
// that succeeds still ends as soon as it does.
#undef QTRY_VERIFY
#define QTRY_VERIFY(expr) QTRY_VERIFY_WITH_TIMEOUT(expr, 20000)
#undef QTRY_VERIFY2
#define QTRY_VERIFY2(expr, messageExpression) QTRY_VERIFY2_WITH_TIMEOUT(expr, messageExpression, 20000)
#undef QTRY_COMPARE
#define QTRY_COMPARE(expr, expected) QTRY_COMPARE_WITH_TIMEOUT(expr, expected, 20000)

#include <functional>

class HeadsetControlDevice;

namespace TestEnv
{
// Call from initMain(), before the application object exists
void setUp();

// The private XDG_CONFIG_HOME, XDG_DATA_HOME and the folder for scratch files
QString configHome();
QString dataHome();
QString scratch();

// Where Headroom writes surround and Game/Chat configs
QString filterChainDir();

// Removes Headroom's config and anything a test left in the private home
void resetHome();

// A session bus is there (the tests run under dbus-run-session)
bool haveSessionBus();

// Points Headroom at the fake headsetcontrol and waits for the headsets in it
HeadsetControlDevice *startHeadsets(int expected = 1);
// Unplugs every headset and stops polling, so the next test starts clean
void stopHeadsets();

// Runs the event loop until done() or the time is up
bool waitUntil(const std::function<bool()> &done, int ms = 20000);
}

// The fake headsetcontrol's state
namespace FakeHeadset
{
// A Logitech G733 as headsetcontrol reports it
QJsonObject g733(int level = 80, const QString &status = QStringLiteral("BATTERY_AVAILABLE"));
// A headset with sidetone only and no battery
QJsonObject wired();

void setDevices(const QJsonArray &devices);
// "ok", "badjson", "notobject", "empty" or "fail"
void setMode(const QString &mode);
// The settings it was asked to apply since the last clear, one list per run
QList<QStringList> log();
void clearLog();
// Every argument it was given, run after run, as one list
QStringList loggedArguments();
}

// The fake pactl and systemctl's shared state: the outputs, the streams
// playing into them, and what was run
namespace FakeAudio
{
constexpr auto HeadsetSink = "alsa_output.usb-Logitech_G733_Gaming_Headset-00.analog-stereo";
constexpr auto SpeakerSink = "alsa_output.pci-0000_00_1f.3.analog-stereo";

// A headset output (with its USB IDs) and speakers, speakers the default
void reset();
QJsonObject state();
void write(const QJsonObject &state);

QString defaultSink();
void setDefaultSink(const QString &sink);
bool hasSink(const QString &name);
QString sinkName(int index);

// A stream from an app, playing into the given output; returns its index
int addStream(const QString &appName, const QString &binary, const QString &sink);
void removeStream(int index);
// The output a stream plays into, and its volume, by index or by node name
QString streamSink(int index);
int streamVolume(const QString &nodeName);
QString streamSinkByNodeName(const QString &nodeName);

void setFailRestart(bool fail);
void setCrashRestart(bool crash);
int restarts();
// Every pactl and systemctl run, oldest first
QList<QStringList> log();
void clearLog();
}

/**
 * Answers D-Bus calls to a service name and path the test owns, the way the
 * real service would, and keeps every call. Reply decides what to send back.
 */
class DBusService : public QDBusVirtualObject
{
    Q_OBJECT

public:
    using Reply = std::function<QDBusMessage(const QDBusMessage &call)>;

    DBusService(const QString &service, const QString &path, Reply reply = nullptr);
    ~DBusService() override;

    bool isRegistered() const;
    QList<QDBusMessage> calls() const;
    // The calls to one method
    QList<QDBusMessage> calls(const QString &method) const;
    void clear();
    void setReply(Reply reply);

    QString introspect(const QString &path) const override;
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override;

private:
    QString m_service;
    QString m_path;
    Reply m_reply;
    bool m_registered = false;
    QList<QDBusMessage> m_calls;
};

// The desktop's notification server, keeping what Headroom shows
DBusService *makeNotificationServer();
// Plasma's on-screen display service
DBusService *makePlasmaOsd();
