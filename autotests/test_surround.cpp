// Virtual 7.1 surround: the filter-chain config each headset gets, turning it
// on and off (with and without making it the default output), the service
// restart natively and in a Flatpak, profiles, and moving old settings over.

#include "devicesurround.h"
#include "headsetcontrol.h"
#include "headsetcontroldevice.h"
#include "headsetkontrolconfig.h"
#include "hrirgenerator.h"
#include "testenv.h"
#include "virtualsurround.h"

#include <QDBusObjectPath>
#include <QProcess>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QtTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
const QString Key = u"f00b-a00c"_s;
const QString SurroundSink = u"effect_input.headsetkontrol-surround-f00b-a00c"_s;
const QString SurroundStream = u"effect_output.headsetkontrol-surround-f00b-a00c"_s;

QString configPath()
{
    return TestEnv::filterChainDir() + u"/headroom-surround-f00b-a00c.conf"_s;
}

QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(data);
}

// The config sets key to "value" (it lines up its = signs with spaces)
bool sets(const QString &config, const QString &key, const QString &value)
{
    return config.contains(QRegularExpression(QRegularExpression::escape(key) + u"\\s*=\\s*"_s + QRegularExpression::escape(u"\""_s + value + u"\""_s)));
}

bool idle()
{
    return !VirtualSurround::instance()->busy();
}
}

class TestSurround : public QObject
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
        m_surround = m_device->surround();
        QTRY_COMPARE(m_surround->detectedOutput(), QString::fromLatin1(FakeAudio::HeadsetSink));
        FakeAudio::clearLog();
    }

    void cleanup()
    {
        QTRY_VERIFY(idle());
        qunsetenv("HEADROOM_TEST_FLATPAK");
        qunsetenv("HOST_XDG_CONFIG_HOME");
        QDir(TestEnv::scratch() + u"/host-config"_s).removeRecursively();
    }

    void cleanupTestCase()
    {
        TestEnv::stopHeadsets();
    }

    // Names --------------------------------------------------------------------

    void namesForTheHeadset()
    {
        QCOMPARE(m_surround->key(), Key);
        QCOMPARE(m_surround->sinkName(), SurroundSink);
        QCOMPARE(m_surround->surroundName(), u"G733 Gaming Headset Virtual Surround"_s);
        QCOMPARE(m_surround->detectedOutputName(), u"G733 Gaming Headset Analog Stereo"_s);
        QVERIFY(!m_surround->enabled());
    }

    void outputsListed()
    {
        const auto outputs = VirtualSurround::instance()->outputDevices();
        QStringList names;
        for (const auto &output : outputs)
            names << output.toMap().value(u"value"_s).toString();
        QVERIFY(names.contains(QString::fromLatin1(FakeAudio::HeadsetSink)));
        QVERIFY(names.contains(QString::fromLatin1(FakeAudio::SpeakerSink)));
    }

    // On and off ------------------------------------------------------------------

    void turningOnWritesTheConfigAndMakesItTheDefault()
    {
        QSignalSpy info(m_surround, &DeviceSurround::infoMessage);
        m_surround->setMakeDefault(true);
        m_surround->setEnabled(true);
        QVERIFY(m_surround->enabled());
        QTRY_VERIFY(idle());

        const QString config = readFile(configPath());
        QVERIFY(sets(config, u"node.name"_s, SurroundSink));
        QVERIFY(sets(config, u"node.name"_s, SurroundStream));
        QVERIFY(sets(config, u"target.object"_s, QString::fromLatin1(FakeAudio::HeadsetSink)));
        QVERIFY(sets(config, u"node.description"_s, u"G733 Gaming Headset Virtual Surround"_s));
        QVERIFY(config.contains(u"builtin-spherical-head-v1.wav"_s));
        // The 14 HeSuVi channels, and the LFE through the center's pair
        QCOMPARE(config.count(u"type = builtin label = convolver"_s), 16);
        for (int channel = 0; channel < 14; ++channel)
            QVERIFY(config.contains(u"channel = %1 }"_s.arg(channel)));

        QCOMPARE(FakeAudio::restarts(), 1);
        QVERIFY(FakeAudio::hasSink(SurroundSink));
        QTRY_COMPARE(FakeAudio::defaultSink(), SurroundSink);
        QTRY_COMPARE(info.count(), 1);
        QCOMPARE(info.first().first().toString(), u"Virtual surround is on and \"G733 Gaming Headset Virtual Surround\" is now your default output."_s);
        // The surround plays into the headset
        QCOMPARE(FakeAudio::streamSinkByNodeName(SurroundStream), QString::fromLatin1(FakeAudio::HeadsetSink));
    }

    void turningOnWithoutChangingTheDefault()
    {
        QSignalSpy info(m_surround, &DeviceSurround::infoMessage);
        m_surround->setMakeDefault(false);
        m_surround->setEnabled(true);
        QTRY_COMPARE(info.count(), 1);
        QCOMPARE(info.first().first().toString(),
                 u"Virtual surround is on. Choose \"G733 Gaming Headset Virtual Surround\" as the output in your game or app."_s);
        QCOMPARE(FakeAudio::defaultSink(), QString::fromLatin1(FakeAudio::SpeakerSink));
    }

    void turningOffGivesTheDefaultBackToTheHeadset()
    {
        m_surround->setMakeDefault(true);
        QSignalSpy turnedOn(m_surround, &DeviceSurround::infoMessage);
        m_surround->setEnabled(true);
        // Done once it says so: that comes after pactl has made it the default
        QTRY_COMPARE(turnedOn.count(), 1);
        QCOMPARE(FakeAudio::defaultSink(), SurroundSink);
        QTRY_VERIFY(idle());

        QSignalSpy info(m_surround, &DeviceSurround::infoMessage);
        m_surround->setEnabled(false);
        QVERIFY(!m_surround->enabled());
        QVERIFY(!QFile::exists(configPath()));
        QTRY_COMPARE(info.count(), 1);
        QCOMPARE(info.first().first().toString(), u"Virtual surround is off for this headset."_s);
        QVERIFY(!FakeAudio::hasSink(SurroundSink));
        QTRY_COMPARE(FakeAudio::defaultSink(), QString::fromLatin1(FakeAudio::HeadsetSink));
        QCOMPARE(FakeAudio::restarts(), 2);
    }

    void turningOnTwiceDoesNothingMore()
    {
        m_surround->setEnabled(true);
        QTRY_VERIFY(idle());
        m_surround->setEnabled(true);
        QTest::qWait(200);
        QCOMPARE(FakeAudio::restarts(), 1);
    }

    void playsThroughTheChosenOutput()
    {
        m_surround->setOutputDevice(QString::fromLatin1(FakeAudio::SpeakerSink));
        QCOMPARE(m_surround->target(), QString::fromLatin1(FakeAudio::SpeakerSink));
        m_surround->setEnabled(true);
        QTRY_VERIFY(idle());
        QVERIFY(sets(readFile(configPath()), u"target.object"_s, QString::fromLatin1(FakeAudio::SpeakerSink)));
        QCOMPARE(FakeAudio::streamSinkByNodeName(SurroundStream), QString::fromLatin1(FakeAudio::SpeakerSink));
    }

    void settingsAreKeptPerHeadset()
    {
        m_surround->setMakeDefault(false);
        m_surround->setOutputDevice(QString::fromLatin1(FakeAudio::SpeakerSink));
        auto group = HeadsetKontrolConfig::instance()->config()->group(u"0xf00b"_s).group(u"0xa00c"_s);
        QCOMPARE(group.readEntry("SurroundMakeDefault", true), false);
        QCOMPARE(group.readEntry("SurroundOutputDevice", QString()), QString::fromLatin1(FakeAudio::SpeakerSink));
    }

    // Errors ---------------------------------------------------------------------

    void noOutputFound()
    {
        // Without the headset's output, Headroom can't tell where surround should play
        QJsonObject state = FakeAudio::state();
        QJsonArray sinks;
        for (const auto &sink : state.value(u"sinks"_s).toArray()) {
            if (sink.toObject().value(u"name"_s).toString() != QLatin1String(FakeAudio::HeadsetSink))
                sinks.append(sink);
        }
        state[u"sinks"_s] = sinks;
        FakeAudio::write(state);
        VirtualSurround::instance()->refresh();
        QTRY_VERIFY(m_surround->detectedOutput().isEmpty());

        QSignalSpy errors(m_surround, &DeviceSurround::errorOccurred);
        m_surround->setEnabled(true);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.first().first().toString(), u"Could not find this headset's audio output. Choose it under \"Play through\"."_s);
        QVERIFY(!m_surround->enabled());
        QVERIFY(!QFile::exists(configPath()));
    }

    void profileThatIsNotAnHrir()
    {
        const QString bad = TestEnv::scratch() + u"/stereo.wav"_s;
        writeFile(bad, "RIFF\0\0\0\0WAVEjunk");
        m_surround->setProfile(bad);
        QSignalSpy errors(m_surround, &DeviceSurround::errorOccurred);
        m_surround->setEnabled(true);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.first().first().toString(), u"The surround profile stereo.wav is missing or not a 14-channel HRIR file."_s);
        QVERIFY(!m_surround->enabled());
    }

    void restartFails()
    {
        FakeAudio::setFailRestart(true);
        QSignalSpy errors(VirtualSurround::instance(), &VirtualSurround::errorOccurred);
        QSignalSpy info(m_surround, &DeviceSurround::infoMessage);
        m_surround->setEnabled(true);
        QTRY_COMPARE(errors.count(), 1);
        QVERIFY(errors.first().first().toString().startsWith(u"Could not restart PipeWire's filter-chain service:"_s));
        QTRY_VERIFY(idle());
        QCOMPARE(info.count(), 0);
        QCOMPARE(FakeAudio::defaultSink(), QString::fromLatin1(FakeAudio::SpeakerSink));
        FakeAudio::setFailRestart(false);
    }

    void aCrashedRestartAnswersOnce()
    {
        // Each request is answered once, and one asked for meanwhile still runs
        FakeAudio::setCrashRestart(true);
        int first = 0, second = 0, secondOk = 0;
        VirtualSurround::instance()->requestRestart([&](bool) {
            ++first;
            FakeAudio::setCrashRestart(false);
        });
        VirtualSurround::instance()->requestRestart([&](bool ok) {
            ++second;
            secondOk += ok;
        });
        QTRY_COMPARE(second, 1);
        QTRY_VERIFY(!VirtualSurround::instance()->busy());
        QTest::qWait(500);
        QCOMPARE(first, 1);
        QCOMPARE(second, 1);
        QCOMPARE(secondOk, 1);
        QCOMPARE(FakeAudio::restarts(), 1);
    }

    void restartsRequestedTogetherAreAllAnswered()
    {
        int answered = 0;
        VirtualSurround::instance()->requestRestart([&](bool ok) {
            answered += ok;
        });
        VirtualSurround::instance()->requestRestart([&](bool ok) {
            answered += ok;
        });
        VirtualSurround::instance()->requestRestart([&](bool ok) {
            answered += ok;
        });
        QTRY_COMPARE(answered, 3);
        QTRY_VERIFY(idle());
        // The later ones share one more restart, since the first may have read the old configs
        QCOMPARE(FakeAudio::restarts(), 2);
    }

    // Profiles -----------------------------------------------------------------------

    void builtInProfileIsListedFirst()
    {
        const auto profiles = VirtualSurround::instance()->profiles();
        QVERIFY(!profiles.isEmpty());
        QCOMPARE(profiles.first().toMap().value(u"display"_s).toString(), u"Built-in (simple head model)"_s);
        QVERIFY(profiles.first().toMap().value(u"value"_s).toString().isEmpty());
    }

    void importAProfile()
    {
        const QString source = TestEnv::scratch() + u"/My Room.wav"_s;
        QVERIFY(HrirGenerator::writeSphericalHeadHrir(source));
        const QString imported = VirtualSurround::instance()->importProfile(QUrl::fromLocalFile(source));
        QVERIFY(!imported.isEmpty());
        QVERIFY(QFile::exists(imported));
        QVERIFY(imported.startsWith(TestEnv::dataHome()));

        bool listed = false;
        for (const auto &profile : VirtualSurround::instance()->profiles()) {
            const auto map = profile.toMap();
            if (map.value(u"value"_s).toString() == imported) {
                QCOMPARE(map.value(u"display"_s).toString(), u"My Room (imported)"_s);
                listed = true;
            }
        }
        QVERIFY(listed);

        // And it can be used
        m_surround->setProfile(imported);
        m_surround->setEnabled(true);
        QVERIFY(readFile(configPath()).contains(imported));
    }

    void importRefusesOtherFiles()
    {
        const QString source = TestEnv::scratch() + u"/song.mp3"_s;
        writeFile(source, "ID3 not a wav");
        QSignalSpy errors(VirtualSurround::instance(), &VirtualSurround::errorOccurred);
        QVERIFY(VirtualSurround::instance()->importProfile(QUrl::fromLocalFile(source)).isEmpty());
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.first().first().toString(), u"song.mp3 is not a 14-channel HeSuVi HRIR file (found no channels)."_s);
    }

    // Older versions ------------------------------------------------------------------

    void oldSingleConfigMovesToTheHeadset()
    {
        // Version 1 had one surround config for every headset, and global settings
        TestEnv::stopHeadsets();
        writeFile(TestEnv::filterChainDir() + u"/headsetkontrol-virtual-surround.conf"_s, "# old\n");
        HeadsetKontrolConfig::instance()->setSurroundMakeDefault(false);
        HeadsetKontrolConfig::instance()->save();

        FakeHeadset::setDevices({FakeHeadset::g733()});
        m_device = TestEnv::startHeadsets();
        QVERIFY(m_device);
        m_surround = m_device->surround();
        QTRY_VERIFY(m_surround->enabled());
        QVERIFY(!QFile::exists(TestEnv::filterChainDir() + u"/headsetkontrol-virtual-surround.conf"_s));
        QCOMPARE(m_surround->makeDefault(), false);
        QTRY_VERIFY(idle());
        QVERIFY(FakeAudio::hasSink(SurroundSink));
    }

    // Flatpak ------------------------------------------------------------------------

    void flatpakRestartsThroughSystemdOnDBus()
    {
        // In the sandbox there's no systemctl: Headroom asks systemd over D-Bus,
        // and writes the config in the host's config folder
        const QString hostConfig = TestEnv::scratch() + u"/host-config"_s;
        qputenv("HEADROOM_TEST_FLATPAK", "1");
        qputenv("HOST_XDG_CONFIG_HOME", hostConfig.toUtf8());

        DBusService systemd(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, [hostConfig](const QDBusMessage &call) {
            if (call.member() == "RestartUnit"_L1) {
                // What the real systemd would do: restart the fake filter-chain,
                // reading the host's config folder
                QProcess restart;
                auto env = QProcessEnvironment::systemEnvironment();
                env.insert(u"XDG_CONFIG_HOME"_s, hostConfig);
                restart.setProcessEnvironment(env);
                restart.start(QStringLiteral(HEADROOM_FAKEBIN_DIR) + u"/systemctl"_s, {u"--user"_s, u"restart"_s, u"filter-chain.service"_s});
                restart.waitForFinished();
                return call.createReply(QVariant::fromValue(QDBusObjectPath(u"/org/freedesktop/systemd1/job/1"_s)));
            }
            return call.createReply(QVariantList{false, QVariant()});
        });
        QVERIFY(systemd.isRegistered());

        m_surround->setEnabled(true);
        QTRY_VERIFY(idle());
        const QString config = hostConfig + u"/pipewire/filter-chain.conf.d/headroom-surround-f00b-a00c.conf"_s;
        QVERIFY(QFile::exists(config));
        QVERIFY(!QFile::exists(configPath()));

        QCOMPARE(systemd.calls(u"EnableUnitFiles"_s).size(), 1);
        QCOMPARE(systemd.calls(u"EnableUnitFiles"_s).first().arguments().first().toStringList(), QStringList{u"filter-chain.service"_s});
        QCOMPARE(systemd.calls(u"RestartUnit"_s).size(), 1);
        QCOMPARE(systemd.calls(u"RestartUnit"_s).first().arguments(), (QVariantList{u"filter-chain.service"_s, u"replace"_s}));
        QVERIFY(FakeAudio::hasSink(SurroundSink));
        // No systemctl was run from inside the "sandbox"
        for (const auto &run : FakeAudio::log())
            QVERIFY(run.first() != "systemctl"_L1 || run.contains(u"restart"_s));
    }

    void flatpakRestartFailure()
    {
        qputenv("HEADROOM_TEST_FLATPAK", "1");
        qputenv("HOST_XDG_CONFIG_HOME", (TestEnv::scratch() + u"/host-config"_s).toUtf8());
        DBusService systemd(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, [](const QDBusMessage &call) {
            if (call.member() == "RestartUnit"_L1)
                return call.createErrorReply(u"org.freedesktop.systemd1.NoSuchUnit"_s, u"Unit filter-chain.service not found."_s);
            return call.createReply(QVariantList{false, QVariant()});
        });
        QVERIFY(systemd.isRegistered());

        QSignalSpy errors(VirtualSurround::instance(), &VirtualSurround::errorOccurred);
        m_surround->setEnabled(true);
        QTRY_COMPARE(errors.count(), 1);
        QCOMPARE(errors.first().first().toString(), u"Could not restart PipeWire's filter-chain service: Unit filter-chain.service not found."_s);
        QTRY_VERIFY(idle());
    }

private:
    std::unique_ptr<DBusService> m_notifications;
    HeadsetControlDevice *m_device = nullptr;
    DeviceSurround *m_surround = nullptr;
};

QTEST_MAIN(TestSurround)
#include "test_surround.moc"
