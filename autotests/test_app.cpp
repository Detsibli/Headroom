// The real program, end to end: its command line, every page drawn (off
// screen) without QML errors, a second launch handing --wheel-mode and
// --profile to the running copy, and the files that ship with it.

#include "testenv.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDBusConnectionInterface>
#include <QImage>
#include <QImageReader>
#include <QProcess>
#include <QRegularExpression>
#include <QXmlStreamReader>
#include <QtTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
const QString App = QStringLiteral(HEADROOM_APP_BINARY);
const QString Source = QStringLiteral(HEADROOM_SOURCE_DIR);

// QML problems worth failing for (missing modules, bad bindings, script errors)
const QRegularExpression QmlError(uR"(\.qml:\d+(:\d+)?: .*(Error|is not defined|Cannot read|Cannot assign|Unable to assign|is not a type|not installed|Cannot call|failed to load))"_s);

QString readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

void writeConfig()
{
    KConfig config(TestEnv::configHome() + u"/headroomrc"_s, KConfig::SimpleConfig);
    // Past the one-time setup, onto the headsets
    config.group(u"UserInterface"_s).writeEntry("SetupDone", true);
    // The program is the real one: tell it where the fake HeadsetControl is, so it
    // never finds a real one (PATH, or the one installed with Headroom)
    config.group(u"HeadsetControl"_s).writeEntry("ExecutablePath", QString(QStringLiteral(HEADROOM_FAKEBIN_DIR) + u"/headsetcontrol"_s));
    // A profile for --profile
    auto profiles = config.group(u"Profiles"_s);
    profiles.writeEntry("Order", QStringList{u"Profile-calls"_s, u"Profile-gaming"_s});
    auto gaming = profiles.group(u"Profile-gaming"_s);
    gaming.writeEntry("Name", u"Gaming"_s);
    gaming.writeEntry("WheelMode", u"game-chat"_s);
    gaming.writeEntry("Surround", true);
    auto calls = profiles.group(u"Profile-calls"_s);
    calls.writeEntry("Name", u"Calls"_s);
    calls.writeEntry("Icon", u"call-start"_s);
    calls.writeEntry("WheelMode", u"volume"_s);
    calls.writeEntry("Light", false);
    config.sync();
}

struct Run {
    int exitCode = -1;
    QString output;
};

Run run(const QStringList &arguments, const QProcessEnvironment &extra = {}, int timeoutMs = 30000)
{
    QProcess process;
    auto env = QProcessEnvironment::systemEnvironment();
    for (const auto &key : extra.keys())
        env.insert(key, extra.value(key));
    process.setProcessEnvironment(env);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(App, arguments);
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished();
    }
    return {process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1, QString::fromUtf8(process.readAll())};
}

QStringList qmlErrors(const QString &output)
{
    QStringList errors;
    for (const auto &line : output.split(u'\n')) {
        if (QmlError.match(line).hasMatch())
            errors << line;
    }
    return errors;
}

int distinctColors(const QImage &image)
{
    QSet<QRgb> colors;
    for (int y = 0; y < image.height(); y += 4) {
        for (int x = 0; x < image.width(); x += 4)
            colors.insert(image.pixel(x, y));
    }
    return colors.size();
}
}

class TestApp : public QObject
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
        QVERIFY(QFile::exists(App));
        QVERIFY(TestEnv::haveSessionBus());
        // The real program reads the real /sys/class/input: in Game/Chat mode it
        // would grab a wheel with the fake headset's IDs, so no real one may have them
        const QDir inputs(u"/sys/class/input"_s);
        for (const auto &entry : inputs.entryList({u"event*"_s}, QDir::Dirs | QDir::System)) {
            QFile vendor(inputs.filePath(entry) + u"/device/id/vendor"_s), product(inputs.filePath(entry) + u"/device/id/product"_s);
            if (vendor.open(QIODevice::ReadOnly) && product.open(QIODevice::ReadOnly))
                QVERIFY2(!(vendor.readAll().trimmed() == "f00b" && product.readAll().trimmed() == "a00c"), "A real input device has the fake headset's IDs");
        }
        FakeAudio::reset();
        FakeHeadset::setDevices({FakeHeadset::g733()});
        writeConfig();
    }

    // The command line ----------------------------------------------------------------

    void version()
    {
        const auto result = run({u"--version"_s});
        QCOMPARE(result.exitCode, 0);
        QVERIFY2(QRegularExpression(u"^headroom \\d+\\.\\d+"_s).match(result.output.trimmed().split(u'\n').last()).hasMatch(), qPrintable(result.output));
    }

    void help()
    {
        const auto result = run({u"--help"_s});
        QCOMPARE(result.exitCode, 0);
        QVERIFY(result.output.contains(u"--wheel-mode <mode>"_s));
        QVERIFY(result.output.contains(u"--profile <name>"_s));
        // Lines wrap at the terminal's width
        QVERIFY(result.output.simplified().contains(u"volume, game-chat, or toggle"_s));
    }

    void unknownOption()
    {
        const auto result = run({u"--frobnicate"_s});
        QVERIFY(result.exitCode != 0);
        QVERIFY(result.output.contains(u"frobnicate"_s));
    }

    // Every page -----------------------------------------------------------------------

    void pages_data()
    {
        QTest::addColumn<QString>("show");
        QTest::addColumn<QString>("scheme");
        QTest::newRow("headsets") << QString() << u"light"_s;
        QTest::newRow("headsets, dark") << QString() << u"dark"_s;
        QTest::newRow("a headset") << u"device"_s << u"light"_s;
        QTest::newRow("a headset, dark") << u"device"_s << u"dark"_s;
        QTest::newRow("preferences") << u"preferences"_s << u"light"_s;
        QTest::newRow("about") << u"about"_s << u"light"_s;
        QTest::newRow("chat apps") << u"chatapps"_s << u"light"_s;
        QTest::newRow("menu") << u"menu"_s << u"light"_s;
        QTest::newRow("setup: welcome") << u"setup:welcome"_s << u"light"_s;
        QTest::newRow("setup: finish") << u"setup:finish"_s << u"dark"_s;
    }

    void pages()
    {
        QFETCH(QString, show);
        QFETCH(QString, scheme);
        const QString picture = TestEnv::scratch() + u"/page-%1-%2.png"_s.arg(show.isEmpty() ? u"main"_s : QString(show).replace(u':', u'-'), scheme);
        QFile::remove(picture);

        QProcessEnvironment env;
        env.insert(u"HEADROOM_SCREENSHOT"_s, picture);
        env.insert(u"HEADROOM_SCREENSHOT_SHOW"_s, show);
        env.insert(u"HEADROOM_SCREENSHOT_SCHEME"_s, scheme);
        env.insert(u"HEADROOM_SCREENSHOT_SIZE"_s, u"600x900"_s);
        const auto result = run({}, env, 60000);

        QCOMPARE(result.exitCode, 0);
        const QStringList errors = qmlErrors(result.output);
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(u'\n')));

        const QImage image(picture);
        QVERIFY2(!image.isNull(), qPrintable(result.output.right(2000)));
        QCOMPARE(image.width() / image.devicePixelRatio(), 600);
        QCOMPARE(image.height() / image.devicePixelRatio(), 900);
        // Drawn, not blank
        QVERIFY(distinctColors(image) > 20);
    }

    void darkIsDark()
    {
        const QImage light(TestEnv::scratch() + u"/page-main-light.png"_s);
        const QImage dark(TestEnv::scratch() + u"/page-main-dark.png"_s);
        if (light.isNull() || dark.isNull())
            QSKIP("The pages weren't drawn");
        auto brightness = [](const QImage &image) {
            const QColor c = image.pixelColor(image.width() / 2, image.height() - 20);
            return c.lightness();
        };
        QVERIFY(brightness(dark) < brightness(light));
    }

    // A second launch -----------------------------------------------------------------

    void secondLaunchHandsOverCommands()
    {
        QProcess running;
        running.setProcessChannelMode(QProcess::MergedChannels);
        running.start(App, {});
        QVERIFY(running.waitForStarted());
        auto bus = QDBusConnection::sessionBus().interface();
        QTRY_VERIFY(bus->isServiceRegistered(u"io.github.detsibli.headroom"_s));

        // A shortcut: switch the wheel to Game/Chat
        const auto wheel = run({u"--wheel-mode"_s, u"game-chat"_s});
        QCOMPARE(wheel.exitCode, 0);
        QTRY_COMPARE(FakeAudio::defaultSink(), u"headsetkontrol-game-f00b-a00c"_s);

        // And a profile, by name: back to Volume, lights off
        FakeHeadset::clearLog();
        const auto profile = run({u"--profile"_s, u"calls"_s});
        QCOMPARE(profile.exitCode, 0);
        QTRY_COMPARE(FakeAudio::defaultSink(), QString::fromLatin1(FakeAudio::SpeakerSink));
        QTRY_VERIFY(FakeHeadset::loggedArguments().contains(u"--light"_s));

        // Still just the one copy
        QCOMPARE(running.state(), QProcess::Running);
        running.terminate();
        QVERIFY(running.waitForFinished(10000));
        const QStringList errors = qmlErrors(QString::fromUtf8(running.readAll()));
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(u'\n')));
    }

    void profileOnStartUp()
    {
        // Started with a profile (autostart, a shortcut): surround and Game/Chat come
        // on too, not just the lights. It waits for the headset's audio output first.
        const QString config = TestEnv::filterChainDir();
        QDir(config).removeRecursively();
        QProcess app;
        app.setProcessChannelMode(QProcess::MergedChannels);
        app.start(App, {u"--profile"_s, u"gaming"_s});
        QVERIFY(app.waitForStarted());
        QTRY_VERIFY(QFile::exists(config + u"/headroom-gamechat-f00b-a00c.conf"_s));
        QTRY_VERIFY(QFile::exists(config + u"/headroom-surround-f00b-a00c.conf"_s));
        QTRY_COMPARE(FakeAudio::defaultSink(), u"headsetkontrol-game-f00b-a00c"_s);
        app.terminate();
        QVERIFY(app.waitForFinished(10000));

        QDir(config).removeRecursively();
        FakeAudio::reset();
    }

    // What ships with it ----------------------------------------------------------------

    void everyNotificationIsDeclared()
    {
        // An event sent without an entry in headroom.notifyrc never shows; an
        // entry the code never sends is a typo or left over
        KConfig notifyrc(Source + u"/headroom.notifyrc"_s, KConfig::SimpleConfig);
        QString code;
        for (const auto &file : QDir(Source + u"/src"_s).entryInfoList({u"*.cpp"_s}))
            code += readFile(file.absoluteFilePath());

        QStringList declared;
        for (const QString &group : notifyrc.groupList()) {
            if (!group.startsWith(u"Event/"_s))
                continue;
            const QString name = group.mid(6);
            declared << name;
            const auto entry = notifyrc.group(group);
            QVERIFY2(!entry.readEntry("Name", QString()).isEmpty(), qPrintable(name));
            QVERIFY2(!entry.readEntry("Action", QString()).isEmpty(), qPrintable(name));
            QVERIFY2(code.contains(u"\""_s + name + u"\""_s), qPrintable(name + u" is never sent"_s));
        }
        QCOMPARE(declared.size(), 6);

        const QRegularExpression direct(uR"re(KNotification\((?:u|QStringLiteral\()"(\w+)")re"_s);
        auto matches = direct.globalMatch(code);
        int count = 0;
        while (matches.hasNext()) {
            const QString name = matches.next().captured(1);
            ++count;
            QVERIFY2(declared.contains(name), qPrintable(name + u" isn't in headroom.notifyrc"_s));
        }
        QVERIFY(count >= 3);
    }

    void icons_data()
    {
        QTest::addColumn<QString>("path");
        for (const auto &file : QDir(Source + u"/icons"_s).entryInfoList({u"*.svg"_s}))
            QTest::newRow(qPrintable(file.fileName())) << file.absoluteFilePath();
    }

    void icons()
    {
        QFETCH(QString, path);
        const QString text = readFile(path);
        QXmlStreamReader xml(text);
        while (!xml.atEnd())
            xml.readNext();
        QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
        // GdkPixbuf (GNOME, Flatpak's icon checks) refuses an SVG with a comment before <svg>
        const int svg = text.indexOf(u"<svg"_s);
        QVERIFY(svg >= 0);
        const int comment = text.indexOf(u"<!--"_s);
        QVERIFY2(comment < 0 || comment > svg, "a comment comes before <svg>");

        QImageReader reader(path);
        const QImage image = reader.read();
        QVERIFY2(!image.isNull(), qPrintable(reader.errorString()));
        QVERIFY(image.width() > 0 && image.height() > 0);
    }

    void desktopFileActionsAreCommandsTheAppKnows()
    {
        const QString desktop = readFile(Source + u"/io.github.detsibli.Headroom.desktop"_s);
        const auto help = run({u"--help"_s}).output;
        auto lines = QRegularExpression(u"^Exec=headroom(.*)$"_s, QRegularExpression::MultilineOption).globalMatch(desktop);
        int count = 0;
        while (lines.hasNext()) {
            const QString arguments = lines.next().captured(1).trimmed();
            ++count;
            if (arguments.isEmpty())
                continue;
            const QString option = arguments.section(u' ', 0, 0);
            QVERIFY2(help.contains(option), qPrintable(option));
        }
        QCOMPARE(count, 3);
    }
};

QTEST_MAIN(TestApp)
#include "test_app.moc"
