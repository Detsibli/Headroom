// Profiles: saving how the headset is set up, the Gaming and Calls presets,
// renaming and removing, applying one (surround, wheel, lights, sidetone),
// which one is active, cycling through them, and "headroom --profile".

#include "devicesurround.h"
#include "devicewheel.h"
#include "headsetcontrol.h"
#include "headsetcontroldevice.h"
#include "headsetkontrolconfig.h"
#include "profilemanager.h"
#include "testenv.h"
#include "virtualsurround.h"

#include <QSignalSpy>
#include <QtTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
QVariantMap entry(const QString &id)
{
    for (const auto &profile : ProfileManager::instance()->profiles()) {
        if (profile.toMap().value(u"id"_s).toString() == id)
            return profile.toMap();
    }
    return {};
}

KConfigGroup profileGroup(const QString &id)
{
    return HeadsetKontrolConfig::instance()->config()->group(u"Profiles"_s).group(id);
}

bool idle(HeadsetControlDevice *device)
{
    return !VirtualSurround::instance()->busy() && !device->wheel()->busy();
}
}

class TestProfiles : public QObject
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
        auto profiles = ProfileManager::instance();
        for (const auto &profile : profiles->profiles())
            profiles->remove(profile.toMap().value(u"id"_s).toString());
        QVERIFY(profiles->profiles().isEmpty());

        TestEnv::stopHeadsets();
        TestEnv::resetHome();
        FakeAudio::reset();
        FakeHeadset::setDevices({FakeHeadset::g733()});
        VirtualSurround::instance()->refresh();
        QTRY_VERIFY(!VirtualSurround::instance()->outputDevices().isEmpty());
        m_device = TestEnv::startHeadsets();
        QVERIFY(m_device);
        QTRY_VERIFY(!m_device->surround()->target().isEmpty());
        m_osd->clear();
    }

    void cleanup()
    {
        if (m_device)
            QTRY_VERIFY(idle(m_device));
    }

    void cleanupTestCase()
    {
        TestEnv::stopHeadsets();
    }

    // Saving ---------------------------------------------------------------------

    void saveTheCurrentSetup()
    {
        m_device->setLightColor(QColor(u"#3366ff"_s));
        m_device->setSidetone(24);
        const QString id = ProfileManager::instance()->saveCurrent(u"  Late night  "_s);
        QVERIFY(id.startsWith(u"Profile-"_s));

        auto group = profileGroup(id);
        QCOMPARE(group.readEntry("Name", QString()), u"Late night"_s);
        QCOMPARE(group.readEntry("Icon", QString()), u"bookmarks"_s);
        QCOMPARE(group.readEntry("WheelMode", QString()), u"volume"_s);
        QCOMPARE(group.readEntry("Surround", true), false);
        QCOMPARE(group.readEntry("Light", false), true);
        QCOMPARE(group.readEntry("LightColor", QString()), u"#3366ff"_s);
        QCOMPARE(group.readEntry("Sidetone", 0), 24);
        QCOMPARE(HeadsetKontrolConfig::instance()->config()->group(u"Profiles"_s).readEntry("Order", QStringList()), QStringList{id});

        QTRY_COMPARE(ProfileManager::instance()->activeId(), id);
        const auto listed = entry(id);
        QCOMPARE(listed.value(u"name"_s).toString(), u"Late night"_s);
        QCOMPARE(listed.value(u"summary"_s).toString(), u"Volume wheel · Lights on · Surround off · Sidetone 24"_s);
        QCOMPARE(listed.value(u"lightColor"_s).toString(), u"#3366ff"_s);
        QVERIFY(listed.value(u"active"_s).toBool());
    }

    void noNameNoProfile()
    {
        QVERIFY(ProfileManager::instance()->saveCurrent(u"   "_s).isEmpty());
        QVERIFY(ProfileManager::instance()->profiles().isEmpty());
    }

    void onlyWhatTheHeadsetCanDo()
    {
        TestEnv::stopHeadsets();
        FakeHeadset::setDevices({FakeHeadset::wired()});
        m_device = TestEnv::startHeadsets();
        QVERIFY(m_device);
        const QString id = ProfileManager::instance()->saveCurrent(u"Wired"_s);
        QVERIFY(!profileGroup(id).hasKey("Light"));
        QVERIFY(profileGroup(id).hasKey("Sidetone"));
    }

    void updateFromCurrent()
    {
        const QString id = ProfileManager::instance()->saveCurrent(u"Mine"_s);
        m_device->setSidetone(90);
        QTRY_VERIFY(ProfileManager::instance()->activeId().isEmpty());
        ProfileManager::instance()->updateFromCurrent(id);
        QCOMPARE(profileGroup(id).readEntry("Sidetone", 0), 90);
        QCOMPARE(profileGroup(id).readEntry("Name", QString()), u"Mine"_s);
        QTRY_COMPARE(ProfileManager::instance()->activeId(), id);
    }

    // Presets ----------------------------------------------------------------------

    void presets_data()
    {
        QTest::addColumn<QString>("preset");
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("icon");
        QTest::addColumn<QString>("summary");
        QTest::newRow("gaming") << u"gaming"_s << u"Gaming"_s << u"input-gaming"_s << u"Game/Chat wheel · Lights on"_s;
        QTest::newRow("calls") << u"calls"_s << u"Calls"_s << u"call-start"_s << u"Volume wheel · Lights off"_s;
    }

    void presets()
    {
        QFETCH(QString, preset);
        QFETCH(QString, name);
        QFETCH(QString, icon);
        QFETCH(QString, summary);
        const QString id = ProfileManager::instance()->addPreset(preset);
        QVERIFY(!id.isEmpty());
        const auto listed = entry(id);
        QCOMPARE(listed.value(u"name"_s).toString(), name);
        QCOMPARE(listed.value(u"iconName"_s).toString(), icon);
        QCOMPARE(listed.value(u"summary"_s).toString(), summary);
    }

    void unknownPreset()
    {
        QVERIFY(ProfileManager::instance()->addPreset(u"karaoke"_s).isEmpty());
        QVERIFY(ProfileManager::instance()->profiles().isEmpty());
    }

    // Renaming and removing --------------------------------------------------------

    void rename()
    {
        const QString id = ProfileManager::instance()->addPreset(u"calls"_s);
        ProfileManager::instance()->rename(id, u" Meetings "_s);
        QCOMPARE(entry(id).value(u"name"_s).toString(), u"Meetings"_s);
        ProfileManager::instance()->rename(id, u""_s);
        QCOMPARE(entry(id).value(u"name"_s).toString(), u"Meetings"_s);
        ProfileManager::instance()->rename(u"Profile-nope"_s, u"Ghost"_s);
        QCOMPARE(ProfileManager::instance()->profiles().size(), 1);
    }

    void remove()
    {
        const QString a = ProfileManager::instance()->addPreset(u"gaming"_s);
        const QString b = ProfileManager::instance()->addPreset(u"calls"_s);
        ProfileManager::instance()->remove(a);
        QCOMPARE(ProfileManager::instance()->profiles().size(), 1);
        QVERIFY(entry(a).isEmpty());
        QVERIFY(!HeadsetKontrolConfig::instance()->config()->group(u"Profiles"_s).hasGroup(a));
        QCOMPARE(HeadsetKontrolConfig::instance()->config()->group(u"Profiles"_s).readEntry("Order", QStringList()), QStringList{b});
    }

    // Applying -------------------------------------------------------------------

    void applyingSetsEverything()
    {
        m_device->setLight(false);
        m_device->setSidetone(0);
        const QString id = ProfileManager::instance()->saveCurrent(u"Quiet"_s);

        m_device->setLightColor(QColor(u"#ff0000"_s));
        m_device->setSidetone(70);
        m_device->surround()->setEnabled(true);
        QTRY_VERIFY(idle(m_device));
        QTRY_VERIFY(ProfileManager::instance()->activeId().isEmpty());

        FakeHeadset::clearLog();
        ProfileManager::instance()->apply(id);
        QVERIFY(!m_device->light());
        QCOMPARE(m_device->sidetone(), 0);
        QVERIFY(!m_device->surround()->enabled());
        QTRY_COMPARE(ProfileManager::instance()->activeId(), id);
        QTRY_VERIFY(FakeHeadset::loggedArguments().contains(u"--light"_s));
        // Applied from the window: nothing on screen
        QTest::qWait(200);
        QVERIFY(m_osd->calls().isEmpty());
    }

    void applyingTheLightColor()
    {
        m_device->setLightColor(QColor(u"#00ff00"_s));
        const QString id = ProfileManager::instance()->saveCurrent(u"Green"_s);
        m_device->setLight(false);
        ProfileManager::instance()->apply(id);
        QVERIFY(m_device->light());
        QCOMPARE(m_device->lightColor(), QColor(u"#00ff00"_s));
    }

    void gamingPresetTurnsOnTheDial()
    {
        const QString id = ProfileManager::instance()->addPreset(u"gaming"_s);
        ProfileManager::instance()->apply(id);
        QCOMPARE(m_device->wheel()->mode(), DeviceWheel::GameChat);
        QTRY_COMPARE(FakeAudio::defaultSink(), u"headsetkontrol-game-f00b-a00c"_s);
        QTRY_COMPARE(ProfileManager::instance()->activeId(), id);
    }

    void surroundComesBeforeTheWheel()
    {
        // Game goes through surround only if surround is on when Game/Chat starts
        m_device->surround()->setMakeDefault(true);
        m_device->surround()->setEnabled(true);
        QTRY_VERIFY(idle(m_device));
        m_device->wheel()->setMode(DeviceWheel::GameChat);
        QTRY_VERIFY(idle(m_device));
        const QString id = ProfileManager::instance()->saveCurrent(u"Immersive"_s);

        m_device->wheel()->setMode(DeviceWheel::Volume);
        QTRY_VERIFY(idle(m_device));
        m_device->surround()->setEnabled(false);
        QTRY_VERIFY(idle(m_device));
        QTRY_COMPARE(FakeAudio::defaultSink(), QString::fromLatin1(FakeAudio::HeadsetSink));

        ProfileManager::instance()->apply(id);
        QTRY_COMPARE(FakeAudio::defaultSink(), u"headsetkontrol-game-f00b-a00c"_s);
        QTRY_VERIFY(idle(m_device));
        QCOMPARE(FakeAudio::streamSinkByNodeName(u"headsetkontrol-game-f00b-a00c-output"_s), u"effect_input.headsetkontrol-surround-f00b-a00c"_s);
    }

    void appliesToEveryHeadset()
    {
        TestEnv::stopHeadsets();
        FakeHeadset::setDevices({FakeHeadset::g733(), FakeHeadset::wired()});
        QVERIFY(TestEnv::startHeadsets(2));
        m_device = HeadsetControl::instance()->getDevice(u"0xf00b"_s, u"0xa00c"_s);
        auto wired = HeadsetControl::instance()->getDevice(u"0x1038"_s, u"0x12b3"_s);
        m_device->setSidetone(10);
        const QString id = ProfileManager::instance()->saveCurrent(u"Ten"_s);
        wired->setSidetone(99);
        QTRY_VERIFY(ProfileManager::instance()->activeId().isEmpty()); // every headset has to match
        ProfileManager::instance()->apply(id);
        QCOMPARE(wired->sidetone(), 10);
        QTRY_COMPARE(ProfileManager::instance()->activeId(), id);
    }

    void activeFollowsChanges()
    {
        const QString calls = ProfileManager::instance()->addPreset(u"calls"_s);
        m_device->setLight(false);
        QTRY_COMPARE(ProfileManager::instance()->activeId(), calls);
        QVERIFY(entry(calls).value(u"active"_s).toBool());
        m_device->setLight(true);
        QTRY_VERIFY(ProfileManager::instance()->activeId().isEmpty());
        QVERIFY(!entry(calls).value(u"active"_s).toBool());
    }

    void noneActiveWithoutAHeadset()
    {
        ProfileManager::instance()->addPreset(u"calls"_s);
        m_device->setLight(false);
        QTRY_VERIFY(!ProfileManager::instance()->activeId().isEmpty());
        TestEnv::stopHeadsets();
        m_device = nullptr;
        QTRY_VERIFY(ProfileManager::instance()->activeId().isEmpty());
    }

    // Cycling and the command line ---------------------------------------------------

    void nextGoesRoundAndAnnounces()
    {
        m_device->setSidetone(1);
        const QString a = ProfileManager::instance()->saveCurrent(u"One"_s);
        m_device->setSidetone(2);
        const QString b = ProfileManager::instance()->saveCurrent(u"Two"_s);
        QTRY_COMPARE(ProfileManager::instance()->activeId(), b);

        ProfileManager::instance()->applyNext();
        QCOMPARE(m_device->sidetone(), 1);
        QTRY_COMPARE(ProfileManager::instance()->activeId(), a);
        QTRY_COMPARE(m_osd->calls(u"showText"_s).size(), 1);
        QCOMPARE(m_osd->calls(u"showText"_s).first().arguments(), (QVariantList{u"bookmarks"_s, u"Profile: One"_s}));

        ProfileManager::instance()->applyNext();
        QTRY_COMPARE(ProfileManager::instance()->activeId(), b);
    }

    void nextWithNoneActiveStartsAtTheFirst()
    {
        m_device->setSidetone(1);
        const QString a = ProfileManager::instance()->saveCurrent(u"One"_s);
        m_device->setSidetone(2);
        ProfileManager::instance()->saveCurrent(u"Two"_s);
        m_device->setSidetone(3);
        QTRY_VERIFY(ProfileManager::instance()->activeId().isEmpty());
        ProfileManager::instance()->applyNext(false);
        QTRY_COMPARE(ProfileManager::instance()->activeId(), a);
    }

    void nextWithNoProfiles()
    {
        ProfileManager::instance()->applyNext();
        QTest::qWait(200);
        QVERIFY(m_osd->calls().isEmpty());
    }

    void profileCommand_data()
    {
        QTest::addColumn<QString>("command");
        QTest::newRow("by name") << u"Gaming"_s;
        QTest::newRow("any case") << u"gAmInG"_s;
        QTest::newRow("by id") << QString();
    }

    void profileCommand()
    {
        QFETCH(QString, command);
        const QString id = ProfileManager::instance()->addPreset(u"gaming"_s);
        ProfileManager::handleCommand(command.isEmpty() ? id : command);
        QCOMPARE(m_device->wheel()->mode(), DeviceWheel::GameChat);
        QTRY_COMPARE(m_osd->calls(u"showText"_s).size(), 1);
        QCOMPARE(m_osd->calls(u"showText"_s).first().arguments().at(1).toString(), u"Profile: Gaming"_s);
    }

    void unknownProfileDoesNothing()
    {
        ProfileManager::instance()->addPreset(u"gaming"_s);
        ProfileManager::handleCommand(u"Nope"_s);
        QCOMPARE(m_device->wheel()->mode(), DeviceWheel::Volume);
    }

    void commandWaitsForAHeadset()
    {
        const QString id = ProfileManager::instance()->addPreset(u"calls"_s);
        TestEnv::stopHeadsets();
        ProfileManager::handleCommand(u"calls"_s);
        FakeHeadset::setDevices({FakeHeadset::g733()});
        m_device = TestEnv::startHeadsets();
        QVERIFY(m_device);
        QTRY_VERIFY(!m_device->light());
        QTRY_COMPARE(ProfileManager::instance()->activeId(), id);
    }

private:
    std::unique_ptr<DBusService> m_notifications;
    std::unique_ptr<DBusService> m_osd;
    HeadsetControlDevice *m_device = nullptr;
};

QTEST_MAIN(TestProfiles)
#include "test_profiles.moc"
