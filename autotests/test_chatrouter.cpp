// Chat routing: voice chat apps that start playing into a headset's Game
// output move to its Chat output by themselves; the Chat Apps list can be
// changed, and what's playing moves with it.

#include "chatrouter.h"
#include "devicesurround.h"
#include "devicewheel.h"
#include "headsetcontrol.h"
#include "headsetcontroldevice.h"
#include "headsetkontrolconfig.h"
#include "testenv.h"
#include "virtualsurround.h"

#include <QProcess>
#include <QSignalSpy>
#include <QtTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
const QString GameSink = u"headsetkontrol-game-f00b-a00c"_s;
const QString ChatSink = u"headsetkontrol-chat-f00b-a00c"_s;

QVariantMap listed(const QString &key)
{
    for (const auto &stream : ChatRouter::instance()->streams()) {
        if (stream.toMap().value(u"key"_s).toString() == key)
            return stream.toMap();
    }
    return {};
}
}

class TestChatRouter : public QObject
{
    Q_OBJECT

public:
    static void initMain()
    {
        TestEnv::setUp();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(TestEnv::haveSessionBus());
        m_notifications.reset(makeNotificationServer());
        m_osd.reset(makePlasmaOsd());
    }

    void init()
    {
        TestEnv::stopHeadsets();
        TestEnv::resetHome();
        FakeAudio::reset();
        FakeHeadset::setDevices({FakeHeadset::g733()});
        VirtualSurround::instance()->refresh();
        QTRY_VERIFY(!VirtualSurround::instance()->outputDevices().isEmpty());
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        QTRY_VERIFY(!device->surround()->target().isEmpty());

        // The headset's wheel as a Game/Chat dial gives the two outputs
        m_wheel = device->wheel();
        m_wheel->setMode(DeviceWheel::GameChat);
        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
        QTRY_VERIFY(!m_wheel->busy());
        ChatRouter::instance()->refresh();
        QTest::qWait(300);
    }

    void cleanup()
    {
        // Streams from this test go, so the next starts with none
        for (const auto &input : FakeAudio::state().value(u"inputs"_s).toArray()) {
            const auto object = input.toObject();
            if (!object.value(u"generated"_s).toBool())
                FakeAudio::removeStream(object.value(u"index"_s).toInt());
        }
        QTRY_VERIFY(!m_wheel || !m_wheel->busy());
        QTRY_VERIFY(!VirtualSurround::instance()->busy());
    }

    void cleanupTestCase()
    {
        TestEnv::stopHeadsets();
    }

    void chatAppMovesToChat()
    {
        const int discord = FakeAudio::addStream(u"WEBRTC VoiceEngine"_s, u"Discord"_s, GameSink);
        QTRY_COMPARE(FakeAudio::streamSink(discord), ChatSink);
        QTRY_VERIFY(listed(u"discord"_s).value(u"inChat"_s).toBool());
        QVERIFY(listed(u"discord"_s).value(u"chat"_s).toBool());
    }

    void gamesStayInGame()
    {
        const int game = FakeAudio::addStream(u"Cyberpunk 2077"_s, u"Cyberpunk2077.exe"_s, GameSink);
        QTRY_VERIFY(!listed(u"cyberpunk2077.exe"_s).isEmpty());
        QTest::qWait(300);
        QCOMPARE(FakeAudio::streamSink(game), GameSink);
        QCOMPARE(listed(u"cyberpunk2077.exe"_s).value(u"chat"_s).toBool(), false);
        QCOMPARE(listed(u"cyberpunk2077.exe"_s).value(u"name"_s).toString(), u"Cyberpunk 2077"_s);
    }

    void onlyFromGame()
    {
        // Playing into the speakers: not Headroom's business
        const int call = FakeAudio::addStream(u"Mumble"_s, u"mumble"_s, QString::fromLatin1(FakeAudio::SpeakerSink));
        QTRY_VERIFY(!listed(u"mumble"_s).isEmpty());
        QTest::qWait(300);
        QCOMPARE(FakeAudio::streamSink(call), QString::fromLatin1(FakeAudio::SpeakerSink));
    }

    void movedOnceOnly()
    {
        // Moved back to Game by hand, it stays there
        const int discord = FakeAudio::addStream(u"Discord"_s, u"discord"_s, GameSink);
        QTRY_COMPARE(FakeAudio::streamSink(discord), ChatSink);
        QProcess::execute(QStringLiteral(HEADROOM_FAKEBIN_DIR) + u"/pactl"_s, {u"move-sink-input"_s, QString::number(discord), GameSink});
        ChatRouter::instance()->refresh();
        QTest::qWait(500);
        QCOMPARE(FakeAudio::streamSink(discord), GameSink);
    }

    void autoRouteCanBeTurnedOff()
    {
        HeadsetKontrolConfig::instance()->setAutoRouteChat(false);
        const int discord = FakeAudio::addStream(u"Discord"_s, u"discord"_s, GameSink);
        QTRY_VERIFY(!listed(u"discord"_s).isEmpty());
        QTest::qWait(300);
        QCOMPARE(FakeAudio::streamSink(discord), GameSink);

        // Turned back on, what's playing now gets a look too
        HeadsetKontrolConfig::instance()->setAutoRouteChat(true);
        QTRY_COMPARE(FakeAudio::streamSink(discord), ChatSink);
    }

    void markingAnAppAsChat()
    {
        const int app = FakeAudio::addStream(u"My Radio"_s, u"radiotray"_s, GameSink);
        QTRY_VERIFY(!listed(u"radiotray"_s).isEmpty());
        ChatRouter::instance()->setAppIsChat(u"radiotray"_s, true);
        QVERIFY(HeadsetKontrolConfig::instance()->chatApps().contains(u"radiotray"_s));
        QTRY_COMPARE(FakeAudio::streamSink(app), ChatSink);

        ChatRouter::instance()->setAppIsChat(u"radiotray"_s, false);
        QVERIFY(!HeadsetKontrolConfig::instance()->chatApps().contains(u"radiotray"_s));
        QTRY_COMPARE(FakeAudio::streamSink(app), GameSink);
    }

    void unmarkingWhileTheMoveIsSlow()
    {
        // The streams are listed while the move to Chat is still under way:
        // that old listing mustn't make Headroom think it's still in Game
        const int app = FakeAudio::addStream(u"My Radio"_s, u"radiotray"_s, GameSink);
        QTRY_VERIFY(!listed(u"radiotray"_s).isEmpty());
        auto state = FakeAudio::state();
        state[u"slowMoves"_s] = 0.6;
        FakeAudio::write(state);
        ChatRouter::instance()->setAppIsChat(u"radiotray"_s, true);
        ChatRouter::instance()->refresh();
        QTRY_COMPARE_WITH_TIMEOUT(FakeAudio::streamSink(app), ChatSink, 5000);
        ChatRouter::instance()->setAppIsChat(u"radiotray"_s, false);
        QTRY_COMPARE_WITH_TIMEOUT(FakeAudio::streamSink(app), GameSink, 5000);
    }

    void markingAndUnmarkingQuickly()
    {
        // Two moves of one stream in a row: it ends where the last one says
        auto state = FakeAudio::state();
        state[u"slowMoves"_s] = 0.3;
        FakeAudio::write(state);
        const int app = FakeAudio::addStream(u"My Radio"_s, u"radiotray"_s, GameSink);
        QTRY_VERIFY(!listed(u"radiotray"_s).isEmpty());
        ChatRouter::instance()->setAppIsChat(u"radiotray"_s, true);
        ChatRouter::instance()->setAppIsChat(u"radiotray"_s, false);
        ChatRouter::instance()->setAppIsChat(u"radiotray"_s, true);
        QTest::qWait(1500);
        QCOMPARE(FakeAudio::streamSink(app), ChatSink);
        QTRY_VERIFY(listed(u"radiotray"_s).value(u"inChat"_s).toBool());
    }

    void unmarkingRemovesEveryMatchingEntry()
    {
        // "discord" on the list matches the app "Discord Canary" (binary discordcanary)
        const int app = FakeAudio::addStream(u"Discord Canary"_s, u"discordcanary"_s, GameSink);
        QTRY_COMPARE(FakeAudio::streamSink(app), ChatSink);
        ChatRouter::instance()->setAppIsChat(u"discordcanary"_s, false);
        QVERIFY(!HeadsetKontrolConfig::instance()->chatApps().contains(u"discord"_s));
        QTRY_COMPARE(FakeAudio::streamSink(app), GameSink);
    }

    void addingAndRemovingByName()
    {
        const int app = FakeAudio::addStream(u"Jitsi Meet"_s, u"jitsi-meet"_s, GameSink);
        QTRY_VERIFY(!listed(u"jitsi-meet"_s).isEmpty());
        ChatRouter::instance()->addApp(u"  Jitsi  "_s);
        QVERIFY(HeadsetKontrolConfig::instance()->chatApps().contains(u"jitsi"_s));
        QTRY_COMPARE(FakeAudio::streamSink(app), ChatSink);

        // Added twice, listed once
        const int count = HeadsetKontrolConfig::instance()->chatApps().size();
        ChatRouter::instance()->addApp(u"JITSI"_s);
        QCOMPARE(HeadsetKontrolConfig::instance()->chatApps().size(), count);
        ChatRouter::instance()->addApp(u"   "_s);
        QCOMPARE(HeadsetKontrolConfig::instance()->chatApps().size(), count);

        ChatRouter::instance()->removeApp(u"jitsi"_s);
        QVERIFY(!HeadsetKontrolConfig::instance()->chatApps().contains(u"jitsi"_s));
    }

    void resetToTheBuiltInList()
    {
        ChatRouter::instance()->addApp(u"jitsi"_s);
        ChatRouter::instance()->removeApp(u"discord"_s);
        ChatRouter::instance()->resetApps();
        const auto apps = HeadsetKontrolConfig::instance()->chatApps();
        QVERIFY(apps.contains(u"discord"_s));
        QVERIFY(!apps.contains(u"jitsi"_s));
    }

    void markingAnAppWithNothingPlaying()
    {
        ChatRouter::instance()->setAppIsChat(u"guildedapp"_s, true);
        QVERIFY(HeadsetKontrolConfig::instance()->chatApps().contains(u"guildedapp"_s));
        // It moves as soon as it plays
        const int app = FakeAudio::addStream(u"Guilded"_s, u"guildedapp"_s, GameSink);
        QTRY_COMPARE(FakeAudio::streamSink(app), ChatSink);
    }

    void headroomsOwnStreamsAreNotApps()
    {
        QTest::qWait(300);
        for (const auto &stream : ChatRouter::instance()->streams()) {
            const QString key = stream.toMap().value(u"key"_s).toString();
            QVERIFY2(!key.startsWith(u"headsetkontrol"_s) && !key.startsWith(u"effect_"_s), qPrintable(key));
        }
    }

    void screenReaderIsLeftOut()
    {
        FakeAudio::addStream(u"speech-dispatcher-espeak-ng"_s, u"sd_espeak-ng"_s, GameSink);
        const int other = FakeAudio::addStream(u"Firefox"_s, u"firefox"_s, GameSink);
        QTRY_VERIFY(!listed(u"firefox"_s).isEmpty());
        QVERIFY(listed(u"sd_espeak-ng"_s).isEmpty());
        QCOMPARE(FakeAudio::streamSink(other), GameSink);
    }

    void oneEntryPerApp()
    {
        FakeAudio::addStream(u"Firefox"_s, u"firefox"_s, GameSink);
        FakeAudio::addStream(u"Firefox"_s, u"firefox"_s, GameSink);
        QTRY_VERIFY(!listed(u"firefox"_s).isEmpty());
        int count = 0;
        for (const auto &stream : ChatRouter::instance()->streams())
            count += stream.toMap().value(u"key"_s).toString() == "firefox"_L1;
        QCOMPARE(count, 1);
    }

private:
    std::unique_ptr<DBusService> m_notifications;
    std::unique_ptr<DBusService> m_osd;
    DeviceWheel *m_wheel = nullptr;
};

QTEST_MAIN(TestChatRouter)
#include "test_chatrouter.moc"
