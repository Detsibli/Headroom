// The volume wheel as a Game/Chat dial: the two outputs it adds, making Game
// the default and handing the default back, the balance and its volumes,
// turning the wheel (with the stop in the middle), the on-screen display,
// Game through virtual surround, and "headroom --wheel-mode".

#include "devicesurround.h"
#include "devicewheel.h"
#include "headsetcontrol.h"
#include "headsetcontroldevice.h"
#include "headsetkontrolconfig.h"
#include "testenv.h"
#include "virtualsurround.h"
#include "wheelinput.h"

#include <QSignalSpy>
#include <QtTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
const QString GameSink = u"headsetkontrol-game-046d-0b1f"_s;
const QString ChatSink = u"headsetkontrol-chat-046d-0b1f"_s;
const QString GameStream = u"headsetkontrol-game-046d-0b1f-output"_s;
const QString ChatStream = u"headsetkontrol-chat-046d-0b1f-output"_s;
const QString SurroundSink = u"effect_input.headsetkontrol-surround-046d-0b1f"_s;
const QString Headset = QString::fromLatin1(FakeAudio::HeadsetSink);
const QString Speakers = QString::fromLatin1(FakeAudio::SpeakerSink);

QString configPath()
{
    return TestEnv::filterChainDir() + u"/headroom-gamechat-046d-0b1f.conf"_s;
}

QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

KConfigGroup headsetGroup()
{
    return HeadsetKontrolConfig::instance()->config()->group(u"0x046d"_s).group(u"0x0b1f"_s);
}

bool idle()
{
    return !VirtualSurround::instance()->busy();
}
}

class TestWheel : public QObject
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
        QVERIFY(m_osd->isRegistered());
    }

    void init()
    {
        TestEnv::stopHeadsets();
        TestEnv::resetHome();
        FakeAudio::reset();
        FakeHeadset::setDevices({FakeHeadset::g733()});
        VirtualSurround::instance()->refresh();
        QTRY_VERIFY(!VirtualSurround::instance()->outputDevices().isEmpty());
        m_device = TestEnv::startHeadsets();
        QVERIFY(m_device);
        m_wheel = m_device->wheel();
        QTRY_VERIFY(!m_device->surround()->target().isEmpty());
        FakeAudio::clearLog();
        m_osd->clear();
        m_osd->setReply(nullptr);
    }

    void cleanup()
    {
        QTRY_VERIFY(idle());
        QTRY_VERIFY(!m_wheel || !m_wheel->busy());
    }

    void cleanupTestCase()
    {
        TestEnv::stopHeadsets();
    }

    // Switching -------------------------------------------------------------------

    void startsAsAVolumeWheel()
    {
        QCOMPARE(m_wheel->mode(), DeviceWheel::Volume);
        QCOMPARE(m_wheel->balance(), 0);
        QCOMPARE(m_wheel->steps(), 10);
        QCOMPARE(m_wheel->gameName(), u"G733 Gaming Headset Game"_s);
        QCOMPARE(m_wheel->chatName(), u"G733 Gaming Headset Chat"_s);
        QVERIFY(!QFile::exists(configPath()));
    }

    void gameChatAddsTwoOutputsAndMakesGameTheDefault()
    {
        QSignalSpy info(m_wheel, &DeviceWheel::infoMessage);
        m_wheel->setMode(DeviceWheel::GameChat);
        QCOMPARE(m_wheel->mode(), DeviceWheel::GameChat);
        QCOMPARE(headsetGroup().readEntry("WheelMode", QString()), u"game-chat"_s);
        QCOMPARE(headsetGroup().readEntry("WheelPreviousDefault", QString()), Speakers);

        const QString config = readFile(configPath());
        QVERIFY(config.contains(u"libpipewire-module-loopback"_s));
        QVERIFY(config.contains(GameSink) && config.contains(ChatSink));

        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
        QVERIFY(FakeAudio::hasSink(ChatSink));
        QCOMPARE(FakeAudio::streamSinkByNodeName(GameStream), Headset);
        QCOMPARE(FakeAudio::streamSinkByNodeName(ChatStream), Headset);
        QCOMPARE(FakeAudio::restarts(), 1);
        QTRY_COMPARE(info.count(), 1);
        QCOMPARE(info.first().first().toString(),
                 u"The wheel is now a Game/Chat dial. Set your voice chat app's output to \"G733 Gaming Headset Chat\"."_s);
        // It looks for the wheel (there's none in the test's private /sys)
        QTRY_COMPARE(m_wheel->inputState(), DeviceWheel::Searching);
    }

    void volumeModeRemovesThemAndGivesTheDefaultBack()
    {
        m_wheel->setMode(DeviceWheel::GameChat);
        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
        QTRY_VERIFY(!m_wheel->busy());

        QSignalSpy info(m_wheel, &DeviceWheel::infoMessage);
        m_wheel->toggleMode();
        QCOMPARE(m_wheel->mode(), DeviceWheel::Volume);
        QVERIFY(!QFile::exists(configPath()));
        QTRY_COMPARE(info.count(), 1);
        QCOMPARE(info.first().first().toString(), u"The wheel controls the volume again."_s);
        QVERIFY(!FakeAudio::hasSink(GameSink));
        QVERIFY(!FakeAudio::hasSink(ChatSink));
        QTRY_COMPARE(FakeAudio::defaultSink(), Speakers);
        QCOMPARE(m_wheel->inputState(), DeviceWheel::Off);
    }

    void defaultGoesToTheHeadsetIfTheOldOneIsGone()
    {
        m_wheel->setMode(DeviceWheel::GameChat);
        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
        QTRY_VERIFY(!m_wheel->busy());
        headsetGroup().writeEntry("WheelPreviousDefault", u"alsa_output.unplugged-usb-dac"_s);

        m_wheel->setMode(DeviceWheel::Volume);
        QTRY_COMPARE(FakeAudio::defaultSink(), Headset);
    }

    void needsTheHeadsetsOutput()
    {
        QJsonObject state = FakeAudio::state();
        QJsonArray sinks;
        for (const auto &sink : state.value(u"sinks"_s).toArray()) {
            if (sink.toObject().value(u"name"_s).toString() != Headset)
                sinks.append(sink);
        }
        state[u"sinks"_s] = sinks;
        FakeAudio::write(state);
        VirtualSurround::instance()->refresh();
        QTRY_VERIFY(m_device->surround()->target().isEmpty());

        QSignalSpy errors(m_wheel, &DeviceWheel::errorOccurred);
        m_wheel->setMode(DeviceWheel::GameChat);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.first().first().toString(), u"Could not find this headset's audio output. Turn the headset on, then try again."_s);
        QCOMPARE(m_wheel->mode(), DeviceWheel::Volume);
        QVERIFY(!QFile::exists(configPath()));
    }

    void comesBackOnTheNextStart()
    {
        m_wheel->setMode(DeviceWheel::GameChat);
        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
        QTRY_VERIFY(!m_wheel->busy());
        const int restarts = FakeAudio::restarts();

        // Headroom starting again finds the same outputs: nothing to restart
        TestEnv::stopHeadsets();
        FakeHeadset::setDevices({FakeHeadset::g733()});
        m_device = TestEnv::startHeadsets();
        QVERIFY(m_device);
        m_wheel = m_device->wheel();
        QCOMPARE(m_wheel->mode(), DeviceWheel::GameChat);
        QTest::qWait(500);
        QCOMPARE(FakeAudio::restarts(), restarts);
        QVERIFY(FakeAudio::hasSink(GameSink));
    }

    void restartFailureLeavesNoHalfState()
    {
        FakeAudio::setFailRestart(true);
        QSignalSpy errors(VirtualSurround::instance(), &VirtualSurround::errorOccurred);
        m_wheel->setMode(DeviceWheel::GameChat);
        QTRY_COMPARE(errors.count(), 1);
        QTRY_VERIFY(!m_wheel->busy());
        // The default is left alone
        QCOMPARE(FakeAudio::defaultSink(), Speakers);
        FakeAudio::setFailRestart(false);
    }

    void unpluggedWhileSwitching()
    {
        // The headset goes while PipeWire restarts and the default output is set:
        // what was waiting on it is dropped, not run on a headset that's gone
        m_wheel->setMode(DeviceWheel::GameChat);
        m_device->surround()->setEnabled(true);
        FakeHeadset::setDevices({});
        QTRY_VERIFY(HeadsetControl::instance()->devices().isEmpty());
        m_device = nullptr;
        m_wheel = nullptr;
        QTRY_VERIFY(idle());
        // Long enough for every retry of the default output to have run
        QTest::qWait(3500);
    }

    // Balance --------------------------------------------------------------------

    void volumes_data()
    {
        QTest::addColumn<int>("balance");
        QTest::addColumn<int>("game");
        QTest::addColumn<int>("chat");
        QTest::newRow("middle") << 0 << 100 << 100;
        QTest::newRow("towards chat") << -4 << 60 << 100;
        QTest::newRow("all chat") << -10 << 0 << 100;
        QTest::newRow("towards game") << 3 << 100 << 70;
        QTest::newRow("all game") << 10 << 100 << 0;
        QTest::newRow("past the end") << 25 << 100 << 0;
        QTest::newRow("past the other end") << -25 << 0 << 100;
    }

    void volumes()
    {
        QFETCH(int, balance);
        QFETCH(int, game);
        QFETCH(int, chat);
        m_wheel->setBalance(balance);
        QCOMPARE(m_wheel->balance(), std::clamp(balance, -10, 10));
        QCOMPARE(m_wheel->gameVolume(), game);
        QCOMPARE(m_wheel->chatVolume(), chat);
    }

    void balanceSetsTheStreamVolumes()
    {
        m_wheel->setMode(DeviceWheel::GameChat);
        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
        QTRY_VERIFY(!m_wheel->busy());

        m_wheel->setBalance(-3);
        QTRY_COMPARE(FakeAudio::streamVolume(GameStream), 70);
        QCOMPARE(FakeAudio::streamVolume(ChatStream), 100);
        m_wheel->setBalance(6);
        QTRY_COMPARE(FakeAudio::streamVolume(ChatStream), 40);
        QCOMPARE(FakeAudio::streamVolume(GameStream), 100);
        QCOMPARE(headsetGroup().readEntry("WheelBalance", 0), 6);
    }

    void savedBalanceIsPutBack()
    {
        headsetGroup().writeEntry("WheelBalance", -5);
        m_wheel->setMode(DeviceWheel::GameChat);
        QTRY_COMPARE(FakeAudio::streamVolume(GameStream), 50);
        QCOMPARE(FakeAudio::streamVolume(ChatStream), 100);
    }

    void balanceFollowsNewStreamsAfterARestart()
    {
        m_wheel->setMode(DeviceWheel::GameChat);
        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
        QTRY_VERIFY(!m_wheel->busy());
        m_wheel->setBalance(-2);
        QTRY_COMPARE(FakeAudio::streamVolume(GameStream), 80);

        // Something else restarts filter-chain: the streams come back with new numbers
        QProcess::execute(QStringLiteral(HEADROOM_FAKEBIN_DIR) + u"/systemctl"_s, {u"--user"_s, u"restart"_s, u"filter-chain.service"_s});
        m_wheel->setBalance(-6);
        QTRY_COMPARE(FakeAudio::streamVolume(GameStream), 40);
    }

    // Turning the wheel ----------------------------------------------------------

    void turningTheWheel()
    {
        auto input = m_wheel->findChild<WheelInput *>();
        QVERIFY(input);
        Q_EMIT input->stepped(-1);
        Q_EMIT input->stepped(-1);
        Q_EMIT input->stepped(-1);
        QCOMPARE(m_wheel->balance(), -3);
        Q_EMIT input->stepped(1);
        QCOMPARE(m_wheel->balance(), -2);
    }

    void aTurnStopsInTheMiddle()
    {
        auto input = m_wheel->findChild<WheelInput *>();
        m_wheel->setBalance(-3);
        Q_EMIT input->stepped(5); // one fast flick
        QCOMPARE(m_wheel->balance(), 0);
        Q_EMIT input->stepped(1); // the same turn goes on
        QCOMPARE(m_wheel->balance(), 0);
        QTest::qWait(150);
        Q_EMIT input->stepped(1); // still turning: it keeps holding
        QCOMPARE(m_wheel->balance(), 0);
        QTest::qWait(500); // a pause, then a new turn goes on past the middle
        Q_EMIT input->stepped(1);
        QCOMPARE(m_wheel->balance(), 1);
    }

    void turningBackIsNotHeld()
    {
        auto input = m_wheel->findChild<WheelInput *>();
        m_wheel->setBalance(2);
        Q_EMIT input->stepped(-4);
        QCOMPARE(m_wheel->balance(), 0);
        // The other way at once is a different turn
        Q_EMIT input->stepped(1);
        QCOMPARE(m_wheel->balance(), 1);
    }

    void turningShowsTheBalance()
    {
        auto input = m_wheel->findChild<WheelInput *>();
        Q_EMIT input->stepped(-3);
        QTRY_COMPARE(m_osd->calls(u"mediaPlayerVolumeChanged"_s).size(), 1);
        const auto call = m_osd->calls(u"mediaPlayerVolumeChanged"_s).first();
        // The bar runs from all Chat (0) to all Game (100)
        QCOMPARE(call.arguments().at(0).toInt(), 35);
        QCOMPARE(call.arguments().at(1).toString(), u"Game 70% · Chat 100%"_s);
        QCOMPARE(call.arguments().at(2).toString(), u"audio-headset"_s);
    }

    void olderPlasmaGetsTheText()
    {
        m_osd->setReply([](const QDBusMessage &call) {
            if (call.member() == "mediaPlayerVolumeChanged"_L1)
                return call.createErrorReply(QDBusError::UnknownMethod, u"No such method"_s);
            return call.createReply();
        });
        auto input = m_wheel->findChild<WheelInput *>();
        Q_EMIT input->stepped(2);
        QTRY_COMPARE(m_osd->calls(u"showText"_s).size(), 1);
        const auto call = m_osd->calls(u"showText"_s).first();
        QCOMPARE(call.arguments(), (QVariantList{u"audio-headset"_s, u"Game 100% · Chat 80%"_s}));
    }

    void displayCanBeTurnedOff()
    {
        m_wheel->setShowOsd(false);
        QCOMPARE(headsetGroup().readEntry("WheelShowOsd", true), false);
        auto input = m_wheel->findChild<WheelInput *>();
        Q_EMIT input->stepped(-1);
        QTest::qWait(300);
        QVERIFY(m_osd->calls().isEmpty());
    }

    // Surround -----------------------------------------------------------------

    void gamePlaysThroughSurroundWhenThatWasTheDefault()
    {
        auto surround = m_device->surround();
        surround->setMakeDefault(true);
        surround->setEnabled(true);
        QTRY_COMPARE(FakeAudio::defaultSink(), SurroundSink);
        QTRY_VERIFY(idle());

        m_wheel->setMode(DeviceWheel::GameChat);
        QVERIFY(m_wheel->gameSurround());
        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
        // Game takes all 7.1 channels into surround; Chat stays plain stereo
        const QString config = readFile(configPath());
        QVERIFY(config.contains(u"[ FL FR FC LFE RL RR SL SR ]"_s));
        QCOMPARE(FakeAudio::streamSinkByNodeName(GameStream), SurroundSink);
        QCOMPARE(FakeAudio::streamSinkByNodeName(ChatStream), Headset);

        // Back to Volume: the default goes back to surround
        QTRY_VERIFY(!m_wheel->busy());
        m_wheel->setMode(DeviceWheel::Volume);
        QTRY_COMPARE(FakeAudio::defaultSink(), SurroundSink);
    }

    void gameSkipsSurroundWhenItWasNotTheDefault()
    {
        auto surround = m_device->surround();
        surround->setMakeDefault(false);
        surround->setEnabled(true);
        QTRY_VERIFY(idle());
        m_wheel->setMode(DeviceWheel::GameChat);
        QVERIFY(!m_wheel->gameSurround());
        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
        QCOMPARE(FakeAudio::streamSinkByNodeName(GameStream), Headset);
    }

    void gameSurroundCanBeSwitched()
    {
        auto surround = m_device->surround();
        surround->setMakeDefault(false);
        surround->setEnabled(true);
        QTRY_VERIFY(idle());
        m_wheel->setMode(DeviceWheel::GameChat);
        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
        QTRY_VERIFY(!m_wheel->busy());

        m_wheel->setGameSurround(true);
        QTRY_COMPARE(FakeAudio::streamSinkByNodeName(GameStream), SurroundSink);
        QTRY_VERIFY(!m_wheel->busy());
        m_wheel->setGameSurround(false);
        QTRY_COMPARE(FakeAudio::streamSinkByNodeName(GameStream), Headset);
    }

    void surroundTurnedOnLaterTakesGameWithIt()
    {
        m_wheel->setMode(DeviceWheel::GameChat);
        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
        QTRY_VERIFY(!m_wheel->busy());

        auto surround = m_device->surround();
        surround->setMakeDefault(true);
        surround->setEnabled(true);
        QTRY_COMPARE(FakeAudio::streamSinkByNodeName(GameStream), SurroundSink);
        QTRY_VERIFY(idle());
        // Game stays the default: surround doesn't take it while the dial is on
        QCOMPARE(FakeAudio::defaultSink(), GameSink);
    }

    // The command line ------------------------------------------------------------

    void wheelModeCommand()
    {
        DeviceWheel::handleCommand(u"game-chat"_s);
        QCOMPARE(m_wheel->mode(), DeviceWheel::GameChat);
        QTRY_VERIFY(!m_wheel->busy());
        DeviceWheel::handleCommand(u"toggle"_s);
        QCOMPARE(m_wheel->mode(), DeviceWheel::Volume);
        QTRY_VERIFY(!m_wheel->busy());
        DeviceWheel::handleCommand(u"toggle"_s);
        QCOMPARE(m_wheel->mode(), DeviceWheel::GameChat);
        QTRY_VERIFY(!m_wheel->busy());
        DeviceWheel::handleCommand(u"volume"_s);
        QCOMPARE(m_wheel->mode(), DeviceWheel::Volume);
        DeviceWheel::handleCommand(u"sideways"_s);
        QCOMPARE(m_wheel->mode(), DeviceWheel::Volume);
    }

    void commandWaitsForTheHeadset()
    {
        // Given at login, before HeadsetControl has found anything
        TestEnv::stopHeadsets();
        DeviceWheel::handleCommand(u"game-chat"_s);
        FakeHeadset::setDevices({FakeHeadset::g733()});
        m_device = TestEnv::startHeadsets();
        QVERIFY(m_device);
        m_wheel = m_device->wheel();
        QTRY_COMPARE(m_wheel->mode(), DeviceWheel::GameChat);
        QTRY_COMPARE(FakeAudio::defaultSink(), GameSink);
    }

    void commandGoesToThePrimaryHeadset()
    {
        TestEnv::stopHeadsets();
        auto wired = FakeHeadset::wired();
        FakeHeadset::setDevices({wired, FakeHeadset::g733()});
        QVERIFY(TestEnv::startHeadsets(2));
        m_device = HeadsetControl::instance()->getDevice(u"0x046d"_s, u"0x0b1f"_s);
        m_wheel = m_device->wheel();
        QTRY_VERIFY(!m_device->surround()->target().isEmpty());
        m_device->setPrimary();

        DeviceWheel::handleCommand(u"game-chat"_s);
        QCOMPARE(m_wheel->mode(), DeviceWheel::GameChat);
    }

    // Permission ----------------------------------------------------------------

    void permissionCommandIsForThisHeadset()
    {
        const QString command = m_wheel->permissionCommand();
        QVERIFY(command.contains(u"ATTRS{idVendor}==\"046d\""_s));
        QVERIFY(command.contains(u"ATTRS{idProduct}==\"0b1f\""_s));
        QVERIFY(command.contains(u"TAG+=\"uaccess\""_s));
        QVERIFY(command.contains(u"/etc/udev/rules.d/70-headroom-wheel-046d-0b1f.rules"_s));
        QVERIFY(command.contains(u"udevadm control --reload"_s));
    }

private:
    std::unique_ptr<DBusService> m_notifications;
    std::unique_ptr<DBusService> m_osd;
    HeadsetControlDevice *m_device = nullptr;
    DeviceWheel *m_wheel = nullptr;
};

QTEST_MAIN(TestWheel)
#include "test_wheel.moc"
