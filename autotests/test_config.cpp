// Starting with the computer (an autostart entry, or the Background portal in
// a Flatpak), and telling how Headroom was installed: the command the desktop
// runs, and which config folder PipeWire and autostart read.

#include "headsetkontrolconfig.h"
#include "packageformat.h"
#include "testenv.h"

#include <QDBusArgument>
#include <QDBusObjectPath>
#include <QtTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
QString autostartFile()
{
    return TestEnv::configHome() + u"/autostart/headroom.desktop"_s;
}

// What Headroom does on start and when the setting changes (a private slot)
void checkAutoStart()
{
    QMetaObject::invokeMethod(HeadsetKontrolConfig::instance(), "checkAutoStart", Qt::DirectConnection);
}

QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}
}

class TestConfig : public QObject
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
    }

    void init()
    {
        TestEnv::resetHome();
    }

    void cleanup()
    {
        qunsetenv("APPIMAGE");
        qunsetenv("HEADROOM_TEST_FLATPAK");
        qunsetenv("HOST_XDG_CONFIG_HOME");
        qunsetenv("FLATPAK_ID");
    }

    // How it was installed --------------------------------------------------------

    void installedNormally()
    {
        QVERIFY(!PackageFormat::isAppImage());
        QVERIFY(!PackageFormat::isFlatpak());
        QVERIFY(PackageFormat::portableAppRun().isEmpty());
        QVERIFY(!PackageFormat::isSelfContained());
        QCOMPARE(PackageFormat::launchCommand(), u"headroom"_s);
        QCOMPARE(PackageFormat::desktopConfigDir(), TestEnv::configHome());
    }

    void appImage()
    {
        qputenv("APPIMAGE", "/home/me/Apps/Headroom x86_64.AppImage");
        QVERIFY(PackageFormat::isAppImage());
        QVERIFY(PackageFormat::isSelfContained());
        // Quoted: the path may have spaces
        QCOMPARE(PackageFormat::launchCommand(), u"\"/home/me/Apps/Headroom x86_64.AppImage\""_s);
    }

    void flatpak()
    {
        qputenv("HEADROOM_TEST_FLATPAK", "1");
        QVERIFY(PackageFormat::isFlatpak());
        QVERIFY(PackageFormat::isSelfContained());
        QCOMPARE(PackageFormat::launchCommand(), u"flatpak run io.github.detsibli.Headroom"_s);
        qputenv("FLATPAK_ID", "io.github.detsibli.Headroom.Devel");
        QCOMPARE(PackageFormat::launchCommand(), u"flatpak run io.github.detsibli.Headroom.Devel"_s);

        // The host's config folder, not the sandbox's own one in ~/.var/app
        QCOMPARE(PackageFormat::desktopConfigDir(), QDir::homePath() + u"/.config"_s);
        qputenv("HOST_XDG_CONFIG_HOME", "/home/me/.config-elsewhere");
        QCOMPARE(PackageFormat::desktopConfigDir(), u"/home/me/.config-elsewhere"_s);
    }

    // Starting with the computer ------------------------------------------------------

    void autostartEntry()
    {
        auto config = HeadsetKontrolConfig::instance();
        config->setAutoStart(true);
        checkAutoStart();
        const QString entry = readFile(autostartFile());
        QVERIFY(entry.contains(u"\nExec=headroom\n"_s));
        QVERIFY(entry.contains(u"Name=Headroom"_s));

        config->setAutoStart(false);
        checkAutoStart();
        QVERIFY(!QFile::exists(autostartFile()));
    }

    void autostartStartsTheAppImage()
    {
        qputenv("APPIMAGE", "/opt/Headroom.AppImage");
        auto config = HeadsetKontrolConfig::instance();
        config->setAutoStart(true);
        checkAutoStart();
        const QString entry = readFile(autostartFile());
        QVERIFY(entry.contains(u"\nExec=\"/opt/Headroom.AppImage\"\n"_s));
        // Its actions start the AppImage too
        QVERIFY(entry.contains(u"\nExec=\"/opt/Headroom.AppImage\" --wheel-mode toggle\n"_s));
    }

    void autostartIsWrittenAgainEachTime()
    {
        // An entry left by an older version (or a moved AppImage) is replaced
        QDir().mkpath(TestEnv::configHome() + u"/autostart"_s);
        QFile old(autostartFile());
        QVERIFY(old.open(QIODevice::WriteOnly));
        old.write("[Desktop Entry]\nExec=/old/place/Headroom.AppImage\n");
        old.close();

        auto config = HeadsetKontrolConfig::instance();
        config->setAutoStart(true);
        checkAutoStart();
        QVERIFY(!readFile(autostartFile()).contains(u"/old/place"_s));
    }

    void flatpakAsksTheBackgroundPortal()
    {
        qputenv("HEADROOM_TEST_FLATPAK", "1");
        DBusService portal(u"org.freedesktop.portal.Desktop"_s, u"/org/freedesktop/portal/desktop"_s, [](const QDBusMessage &call) {
            return call.createReply(QVariant::fromValue(QDBusObjectPath(u"/org/freedesktop/portal/desktop/request/1_1/t"_s)));
        });
        QVERIFY(portal.isRegistered());

        // Changing the setting asks the portal by itself
        auto config = HeadsetKontrolConfig::instance();
        config->setAutoStart(true);
        QTRY_COMPARE(portal.calls(u"RequestBackground"_s).size(), 1);
        auto call = portal.calls(u"RequestBackground"_s).first();
        QCOMPARE(call.interface(), u"org.freedesktop.portal.Background"_s);
        QCOMPARE(call.arguments().at(0).toString(), QString());
        auto options = qdbus_cast<QVariantMap>(call.arguments().at(1).value<QDBusArgument>());
        QCOMPARE(options.value(u"autostart"_s).toBool(), true);
        QCOMPARE(qdbus_cast<QStringList>(options.value(u"commandline"_s)), QStringList{u"headroom"_s});
        QCOMPARE(options.value(u"dbus-activatable"_s).toBool(), false);
        QVERIFY(!options.value(u"reason"_s).toString().isEmpty());
        // The portal writes the entry, not Headroom
        QVERIFY(!QFile::exists(autostartFile()));

        config->setAutoStart(false);
        QTRY_COMPARE(portal.calls(u"RequestBackground"_s).size(), 2);
        call = portal.calls(u"RequestBackground"_s).last();
        options = qdbus_cast<QVariantMap>(call.arguments().at(1).value<QDBusArgument>());
        QCOMPARE(options.value(u"autostart"_s).toBool(), false);
    }

    void flatpakWithoutThePortalStillRuns()
    {
        // Nothing answers on the tests' private bus: a warning, nothing more
        qputenv("HEADROOM_TEST_FLATPAK", "1");
        HeadsetKontrolConfig::instance()->setAutoStart(true);
        QTest::qWait(300);
        QVERIFY(!QFile::exists(autostartFile()));
        HeadsetKontrolConfig::instance()->setAutoStart(false);
    }

    // Settings -------------------------------------------------------------------------

    void settingsAreSavedInHeadroomrc()
    {
        auto config = HeadsetKontrolConfig::instance();
        config->setLowBatteryLevel(33);
        config->save();
        KConfig file(TestEnv::configHome() + u"/headroomrc"_s);
        QCOMPARE(file.group(u"Battery"_s).readEntry("LowBatteryLevel", 0), 33);
    }
};

QTEST_MAIN(TestConfig)
#include "test_config.moc"
