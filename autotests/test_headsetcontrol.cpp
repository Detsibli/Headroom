// Headsets through HeadsetControl: finding the program, detecting headsets
// coming and going, sending lights, color and sidetone, putting saved settings
// back on a headset that wakes up, and what happens when HeadsetControl fails.

#include "headsetcontrol.h"
#include "headsetcontroldevice.h"
#include "headsetcontroldevicebattery.h"
#include "headsetkontrolconfig.h"
#include "testenv.h"

#include <QImage>
#include <QSignalSpy>
#include <QtTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
// The arguments of the runs since the log was cleared contain this pair
bool sent(const QString &option, const QString &value)
{
    for (const auto &run : FakeHeadset::log()) {
        const int i = run.indexOf(option);
        if (i >= 0 && i + 1 < run.size() && run.at(i + 1) == value)
            return true;
    }
    return false;
}

bool sentOption(const QString &option)
{
    return FakeHeadset::loggedArguments().contains(option);
}

KConfigGroup headsetGroup()
{
    return HeadsetKontrolConfig::instance()->config()->group(u"0xf00b"_s).group(u"0xa00c"_s);
}
}

class TestHeadsetControl : public QObject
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

        // Before any test sets the path: Headroom finds HeadsetControl on PATH by itself
        const QString fake = QFileInfo(QStringLiteral(HEADROOM_FAKEBIN_DIR) + u"/headsetcontrol"_s).canonicalFilePath();
        QTRY_COMPARE(HeadsetKontrolConfig::instance()->executablePath(), fake);
    }

    void init()
    {
        TestEnv::stopHeadsets();
        TestEnv::resetHome();
        FakeHeadset::setDevices({FakeHeadset::g733()});
        FakeHeadset::clearLog();
        m_notifications->clear();
    }

    void cleanupTestCase()
    {
        TestEnv::stopHeadsets();
    }

    // Detecting -----------------------------------------------------------

    void detectsAHeadset()
    {
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        QCOMPARE(device->device(), u"Logitech G633/G635/G733/G933/G935"_s);
        QCOMPARE(device->vendor(), u"Logitech"_s);
        QCOMPARE(device->product(), u"G733 Gaming Headset"_s);
        QCOMPARE(device->vendorId(), u"0xf00b"_s);
        QCOMPARE(device->productId(), u"0xa00c"_s);
        QCOMPARE(device->status(), HeadsetControlDevice::Success);
        QCOMPARE(device->capabilities(),
                 HeadsetControlDevice::Capabilities(HeadsetControlDevice::Sidetone | HeadsetControlDevice::Battery | HeadsetControlDevice::Light
                                                    | HeadsetControlDevice::LightColor));
        QCOMPARE(device->battery()->level(), 80);
        QCOMPARE(HeadsetControl::instance()->version(), u"4.3.0"_s);
        QCOMPARE(HeadsetControl::instance()->apiVersion(), u"1.9"_s);
        QCOMPARE(HeadsetControl::instance()->hidApiVersion(), u"0.15.0"_s);
        QVERIFY(HeadsetControl::instance()->isRunning());
    }

    void announcesANewHeadset()
    {
        QVERIFY(TestEnv::startHeadsets());
        QTRY_COMPARE(m_notifications->calls(u"Notify"_s).size(), 1);
        const auto notify = m_notifications->calls(u"Notify"_s).first();
        QCOMPARE(notify.arguments().at(3).toString(), u"New device found"_s);
        QCOMPARE(notify.arguments().at(4).toString(), u"Device Logitech G633/G635/G733/G933/G935 found."_s);
    }

    void noticesAHeadsetGoingAway()
    {
        QVERIFY(TestEnv::startHeadsets());
        QSignalSpy changed(HeadsetControl::instance(), &HeadsetControl::devicesChanged);
        FakeHeadset::setDevices({});
        QTRY_VERIFY(HeadsetControl::instance()->devices().isEmpty());
        QVERIFY(changed.count() >= 1);
        QTRY_VERIFY(!m_notifications->calls(u"Notify"_s).isEmpty());
        QCOMPARE(m_notifications->calls(u"Notify"_s).last().arguments().at(3).toString(), u"Device removed"_s);
    }

    void twoHeadsetsAndThePrimaryOne()
    {
        FakeHeadset::setDevices({FakeHeadset::g733(), FakeHeadset::wired()});
        QVERIFY(TestEnv::startHeadsets(2));
        auto wired = HeadsetControl::instance()->getDevice(u"0x1038"_s, u"0x12b3"_s);
        QVERIFY(wired);
        QVERIFY(!wired->setPrimaryAction()->isChecked());
        wired->setPrimary();
        QCOMPARE(HeadsetKontrolConfig::instance()->primary(), (QStringList{u"0x1038"_s, u"0x12b3"_s}));
        QVERIFY(wired->setPrimaryAction()->isChecked());
    }

    void readsChatMix()
    {
        auto g733 = FakeHeadset::g733();
        g733[u"chatmix"_s] = 42;
        FakeHeadset::setDevices({g733});
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        QTRY_COMPARE(device->chatMix(), 42);
    }

    // Settings ------------------------------------------------------------

    void savedSettingsGoOnANewHeadset()
    {
        auto group = headsetGroup();
        group.writeEntry("Light", false);
        group.writeEntry("Sidetone", 30);
        QVERIFY(TestEnv::startHeadsets());
        QTRY_VERIFY(sent(u"--light"_s, u"0"_s));
        QTRY_VERIFY(sent(u"--sidetone"_s, u"30"_s));
    }

    void lightsOff()
    {
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        device->setLight(true);
        FakeHeadset::clearLog();
        device->setLight(false);
        QVERIFY(!device->light());
        QTRY_VERIFY(sent(u"--light"_s, u"0"_s));
        QCOMPARE(headsetGroup().readEntry("Light", true), false);
    }

    void lightColorTurnsTheLightsOn()
    {
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        device->setLight(false);
        QTRY_VERIFY(sent(u"--light"_s, u"0"_s));
        FakeHeadset::clearLog();
        device->setLightColor(QColor(u"#ff8800"_s));
        QVERIFY(device->light());
        QCOMPARE(device->lightColor(), QColor(u"#ff8800"_s));
        QTRY_VERIFY(sent(u"--light-color"_s, u"ff8800"_s));
        QVERIFY(!sentOption(u"--light"_s));
    }

    void lightsOnUseTheSavedColor()
    {
        // --light 1 would bring back the headset's own effect, so the color goes instead
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        device->setLightColor(QColor(u"#00ff00"_s));
        device->setLight(false);
        QTRY_VERIFY(sent(u"--light"_s, u"0"_s));
        FakeHeadset::clearLog();
        device->setLight(true);
        QTRY_VERIFY(sent(u"--light-color"_s, u"00ff00"_s));
        QVERIFY(!sent(u"--light"_s, u"1"_s));
    }

    void sidetoneAndTurningItBackOn()
    {
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        device->setSidetone(40);
        QTRY_VERIFY(sent(u"--sidetone"_s, u"40"_s));
        QCOMPARE(device->sidetone(), 40);

        FakeHeadset::clearLog();
        device->setSidetoneOn(false);
        QCOMPARE(device->sidetone(), 0);
        QTRY_VERIFY(sent(u"--sidetone"_s, u"0"_s));
        QCOMPARE(device->lastSidetoneLevel(), 40);

        FakeHeadset::clearLog();
        device->setSidetoneOn(true);
        QCOMPARE(device->sidetone(), 40);
        QTRY_VERIFY(sent(u"--sidetone"_s, u"40"_s));
    }

    void sidetoneComesBackInTheMiddleTheFirstTime()
    {
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        QCOMPARE(device->lastSidetoneLevel(), 64);
    }

    void onlyWhatTheHeadsetCanDo()
    {
        FakeHeadset::setDevices({FakeHeadset::wired()});
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        QTRY_VERIFY(sentOption(u"--sidetone"_s)); // its saved settings went on
        FakeHeadset::clearLog();
        device->setLight(false);
        device->setLightColor(Qt::red);
        device->setSidetone(10);
        QTRY_VERIFY(sent(u"--sidetone"_s, u"10"_s));
        QVERIFY(!sentOption(u"--light"_s));
        QVERIFY(!sentOption(u"--light-color"_s));
    }

    void aSettingsRunKeepsTheLastReadings()
    {
        // HeadsetControl reports no battery on a run that changes settings
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        QTRY_COMPARE(device->battery()->level(), 80);
        device->setSidetone(20);
        QTRY_VERIFY(sent(u"--sidetone"_s, u"20"_s));
        QTest::qWait(300);
        QCOMPARE(device->battery()->level(), 80);
        QCOMPARE(device->battery()->status(), HeadsetControlDeviceBattery::Available);
    }

    void settingsGoBackOnWhenTheHeadsetWakesUp()
    {
        headsetGroup().writeEntry("Light", false);
        FakeHeadset::setDevices({FakeHeadset::g733(-1, u"BATTERY_UNAVAILABLE"_s)});
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        QTRY_VERIFY(device->isAsleep());

        FakeHeadset::clearLog();
        FakeHeadset::setDevices({FakeHeadset::g733(70)});
        QTRY_VERIFY(!device->isAsleep());
        QTRY_VERIFY(sent(u"--light"_s, u"0"_s));
    }

    // Pictures --------------------------------------------------------------

    void pictureFromTheIconTheme()
    {
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        QCOMPARE(device->picture(), u"audio-headset"_s);
        device->setPictureIcon(u"headphones"_s);
        QCOMPARE(device->picture(), u"headphones"_s);
        device->setPictureIcon(u"audio-headset"_s);
        QCOMPARE(device->picture(), u"audio-headset"_s);
    }

    void pictureFromAFile()
    {
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        const QString source = TestEnv::scratch() + u"/headset.png"_s;
        QImage image(32, 32, QImage::Format_ARGB32);
        image.fill(Qt::blue);
        QVERIFY(image.save(source));

        QVERIFY(device->setPictureFile(QUrl::fromLocalFile(source)).isEmpty());
        QVERIFY(device->hasCustomPicture());
        const QString copy = QUrl(device->picture()).toLocalFile();
        QVERIFY(copy.startsWith(TestEnv::dataHome() + u"/headroom/pictures/"_s));
        QVERIFY(QFile::exists(copy));

        // Going back to an icon removes the copy
        device->setPictureIcon(QString());
        QVERIFY(!QFile::exists(copy));
        QVERIFY(!device->hasCustomPicture());
    }

    void notAPicture()
    {
        auto device = TestEnv::startHeadsets();
        QVERIFY(device);
        const QString source = TestEnv::scratch() + u"/notes.txt"_s;
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("hello");
        file.close();
        QCOMPARE(device->setPictureFile(QUrl::fromLocalFile(source)), u"notes.txt isn't a picture Headroom can show."_s);
        QVERIFY(!device->hasCustomPicture());
    }

    // Failures ----------------------------------------------------------------

    void unreadableOutput_data()
    {
        QTest::addColumn<QString>("mode");
        QTest::newRow("not JSON") << u"badjson"_s;
        QTest::newRow("not an object") << u"notobject"_s;
    }

    void unreadableOutput()
    {
        QFETCH(QString, mode);
        QVERIFY(TestEnv::startHeadsets());
        QSignalSpy parsing(HeadsetControl::instance(), &HeadsetControl::parsingErrorOccurred);
        FakeHeadset::setMode(mode);
        // Runs already queued may report it too
        QTRY_VERIFY(parsing.count() >= 1);
        QVERIFY(parsing.first().first().toString().startsWith(u"Failed to parse headsetcontrol output"_s));
        QVERIFY(!HeadsetControl::instance()->isRunning());
    }

    void headsetControlFails()
    {
        // A run that fails says why; the headsets go and polling pauses
        QVERIFY(TestEnv::startHeadsets());
        QSignalSpy errors(HeadsetControl::instance(), &HeadsetControl::processErrorOccurred);
        FakeHeadset::setMode(u"fail"_s);
        QTRY_VERIFY(errors.count() >= 1);
        QVERIFY2(errors.first().first().toString().contains(u"hid error"_s), qPrintable(errors.first().first().toString()));
        QTRY_VERIFY(HeadsetControl::instance()->devices().isEmpty());
        QTRY_VERIFY(!HeadsetControl::instance()->isRunning());
    }

    void headsetControlMissing()
    {
        QSignalSpy errors(HeadsetControl::instance(), &HeadsetControl::processErrorOccurred);
        HeadsetKontrolConfig::instance()->setExecutablePath(u"/nonexistent/headsetcontrol"_s);
        QTRY_VERIFY(errors.count() >= 1);
        QVERIFY(HeadsetControl::instance()->devices().isEmpty());
    }

    void reportsHeadsetErrors()
    {
        auto g733 = FakeHeadset::g733();
        g733[u"errors"_s] = QJsonArray{u"Failed to set sidetone"_s};
        FakeHeadset::setDevices({g733});
        QSignalSpy errors(HeadsetControl::instance(), &HeadsetControl::deviceErrorOccurred);
        QVERIFY(TestEnv::startHeadsets());
        QTRY_VERIFY(errors.count() >= 1);
        QCOMPARE(errors.first().at(1).toString(), u"Failed to set sidetone"_s);
    }

    void stoppedWithoutAnUpdateRate()
    {
        QVERIFY(TestEnv::startHeadsets());
        HeadsetKontrolConfig::instance()->setUpdateRate(0);
        QVERIFY(!HeadsetControl::instance()->isRunning());
    }

private:
    std::unique_ptr<DBusService> m_notifications;
};

QTEST_MAIN(TestHeadsetControl)
#include "test_headsetcontrol.moc"
