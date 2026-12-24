#include <KLocalizedTranslator>
#include <QApplication>
#include <QDir>
#include <QFontDatabase>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>
#include <QCommandLineParser>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QFile>
#include <QLibraryInfo>
#include <QScopedPointer>
#include <QUrl>

#include <KAboutData>
#include <KDBusService>
#include <KIconTheme>
#include <KLocalizedContext>
#include <KLocalizedString>

#include "chatrouter.h"
#include "devicewheel.h"
#include "osd.h"
#include "packageformat.h"
#include "profilemanager.h"
#include "headroomversion.h"
#include "migration.h"

using namespace Qt::Literals::StringLiterals;

namespace
{
// GNOME's font, Adwaita Sans. It comes with GNOME, and with GNOME's Flatpak
// runtime (installed for apps like Rufin); otherwise Cantarell, then the system font.
void useGnomeFont()
{
    QString family;
    const QStringList installed = QFontDatabase::families();
    if (installed.contains(u"Adwaita Sans"_s)) {
        family = u"Adwaita Sans"_s;
    } else {
        const QStringList runtimes = {
            u"/var/lib/flatpak/runtime/org.gnome.Platform/x86_64"_s,
            QDir::homePath() + u"/.local/share/flatpak/runtime/org.gnome.Platform/x86_64"_s,
        };
        for (const auto &runtime : runtimes) {
            QDir dir(runtime);
            auto versions = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
            // Newest runtime first
            std::sort(versions.begin(), versions.end(), [](const QString &a, const QString &b) {
                return a.toDouble() > b.toDouble();
            });
            for (const auto &version : std::as_const(versions)) {
                const QString fonts = dir.filePath(version + u"/active/files/share/fonts/Adwaita/"_s);
                const int id = QFontDatabase::addApplicationFont(fonts + u"AdwaitaSans-Regular.ttf"_s);
                if (id < 0)
                    continue;
                QFontDatabase::addApplicationFont(fonts + u"AdwaitaSans-Italic.ttf"_s);
                family = QFontDatabase::applicationFontFamilies(id).value(0);
                break;
            }
            if (!family.isEmpty())
                break;
        }
    }
    if (family.isEmpty() && installed.contains(u"Cantarell"_s))
        family = u"Cantarell"_s;
    if (family.isEmpty())
        return;

    QFont font(family);
    font.setPointSizeF(11);
    QGuiApplication::setFont(font);
}
}

int main(int argc, char *argv[])
{
#ifdef QT_DEBUG
    qSetMessagePattern(QStringLiteral("[%{time yyyy-MM-dd h:mm:ss}] [%{type}] [%{file}:%{line}] %{message}"));
#else
    qSetMessagePattern(QStringLiteral("[%{time yyyy-MM-dd h:mm:ss}] [%{type}] %{message}"));
#endif

    KIconTheme::initTheme();

    // Run from the build folder, without being installed: use the build's
    // copy of the notification events, or notifications don't show at all
    if (QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"knotifications6/headroom.notifyrc"_s).isEmpty()) {
        QByteArray dirs = qgetenv("XDG_DATA_DIRS");
        if (dirs.isEmpty())
            dirs = "/usr/local/share:/usr/share";
        qputenv("XDG_DATA_DIRS", QByteArray(dirs + ':' + HEADROOM_BUILD_DATA_DIR));
    }

    // The window has rounded corners, so it needs a see-through background
    QQuickWindow::setDefaultAlphaBuffer(true);

    QApplication app(argc, argv);
    useGnomeFont();

    // Plasma's style where it's installed. An AppImage doesn't carry it, even when
    // Plasma asks for it: Headroom draws its own controls, so Fusion does then.
    const QString style = qEnvironmentVariable("QT_QUICK_CONTROLS_STYLE", u"org.kde.desktop"_s);
    if (style == "org.kde.desktop"_L1 && !QFile::exists(QLibraryInfo::path(QLibraryInfo::QmlImportsPath) + u"/org/kde/desktop/qmldir"_s)) {
        QQuickStyle::setStyle(u"Fusion"_s);
    } else if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(u"org.kde.desktop"_s);
    }

    KLocalizedString::setApplicationDomain("headroom");

    KAboutData aboutData(u"headroom"_s,
                         u"Headroom"_s,
                         QStringLiteral(HEADROOM_VERSION_STRING),
                         i18n("Battery, lighting, surround sound and a Game/Chat wheel for your headset"),
                         KAboutLicense::GPL_V3,
                         i18n("© 2026 Detsibli. Based on HeadsetKontrol © 2024 Trần Nam Tuấn"));
    aboutData.addAuthor(u"Detsibli"_s, i18nc("@info:credit", "Developer"), QString(), "https://github.com/Detsibli"_L1);
    aboutData.addAuthor(i18n("Trần Nam Tuấn"),
                        i18nc("@info:credit", "Author of HeadsetKontrol, which Headroom is based on"),
                        "tuantran1632001@gmail.com"_L1,
                        "https://gitlab.com/TheBill2001/HeadsetKontrol"_L1);
    aboutData.addCredit(u"Supreme Dreams"_s,
                        i18nc("@info:credit", "The headset in the app icon, from Noun Project (CC BY 3.0)"),
                        QString(),
                        "https://thenounproject.com/browse/icons/term/headset/"_L1);
    aboutData.addCredit(u"Sapd"_s, i18nc("@info:credit", "HeadsetControl, which talks to the headsets"), QString(), "https://github.com/Sapd/HeadsetControl"_L1);
    aboutData.setDesktopFileName("io.github.detsibli.Headroom"_L1);
    // D-Bus name io.github.detsibli.headroom. A Flatpak may only own names under its
    // app ID without extra permission, so there it's io.github.detsibli.Headroom.headroom.
    aboutData.setOrganizationDomain(PackageFormat::isFlatpak() ? "Headroom.detsibli.github.io" : "detsibli.github.io");

    KAboutData::setApplicationData(aboutData);

    // Headroom's own icons, built in: used when they aren't installed in the icon theme
    QIcon::setFallbackSearchPaths(QIcon::fallbackSearchPaths() << u":/icons"_s);
    QGuiApplication::setWindowIcon(QIcon::fromTheme(u"headroom"_s, QIcon(u":/icons/headroom.svg"_s)));

    // Set up before KDBusService, which hands a second launch's arguments to the running one
    const QCommandLineOption wheelModeOption(u"wheel-mode"_s,
                                             i18nc("@info:shell", "What the primary headset's wheel does: volume, game-chat, or toggle."),
                                             u"mode"_s);
    const QCommandLineOption profileOption(u"profile"_s,
                                           i18nc("@info:shell", "Switches the headsets to a saved profile, by name, or to the next one with \"next\"."),
                                           u"name"_s);
    QCommandLineParser parser;
    aboutData.setupCommandLine(&parser);
    parser.addOption(wheelModeOption);
    parser.addOption(profileOption);
    parser.process(app);
    aboutData.processCommandLine(&parser);

    // For development: HEADROOM_SCREENSHOT=<file.png> saves a picture of the
    // window and quits. Run it with QT_QPA_PLATFORM=offscreen to keep it off
    // the screen. HEADROOM_SCREENSHOT_SCHEME=dark, HEADROOM_SCREENSHOT_SHOW=
    // preferences|about|menu, HEADROOM_SCREENSHOT_SCROLL=<pixels> and
    // HEADROOM_SCREENSHOT_SIZE=<width>x<height> set it up.
    const QString screenshotPath = qEnvironmentVariable("HEADROOM_SCREENSHOT");

    // A screenshot run sits beside the running copy instead of handing over to it
    KDBusService service(screenshotPath.isEmpty() ? KDBusService::Unique : KDBusService::Multiple);

    // Only the running copy gets here; a second launch has handed over and quit
    migrateFromHeadsetKontrol();

    // Translation
    QCoreApplication::installTranslator(new KLocalizedTranslator(&app));

    QQmlApplicationEngine engine;

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated, &app, [&service, wheelModeOption, profileOption](QObject *object) {
        if (object && object->objectName() == "root"_L1) {
            QObject::connect(&service, &KDBusService::activateRequested, object, [object, wheelModeOption, profileOption](const QStringList &arguments) {
                QCommandLineParser parser;
                parser.addOption(wheelModeOption);
                parser.addOption(profileOption);
                parser.parse(arguments);
                // A shortcut switching the wheel or the profile: leave the window as it is
                if (parser.isSet(wheelModeOption) || parser.isSet(profileOption)) {
                    if (parser.isSet(wheelModeOption))
                        DeviceWheel::handleCommand(parser.value(wheelModeOption));
                    if (parser.isSet(profileOption))
                        ProfileManager::handleCommand(parser.value(profileOption));
                    return;
                }
                QMetaObject::invokeMethod(object, "restore", Qt::QueuedConnection);
            });
        }
    });

    engine.rootContext()->setContextObject(new KLocalizedContext(&engine));
    // Flatpaks draw their own on-screen display with this engine
    Osd::instance()->setEngine(&engine);
    engine.loadFromModule("io.github.headroom", "Main");

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    if (parser.isSet(wheelModeOption))
        DeviceWheel::handleCommand(parser.value(wheelModeOption));

    // Sends chat apps to Chat from the start, window open or not
    ChatRouter::instance();
    // Profiles: for the tray menu, and to know which one is active
    ProfileManager::instance();
    if (parser.isSet(profileOption))
        ProfileManager::handleCommand(parser.value(profileOption));

    if (!screenshotPath.isEmpty()) {
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        const QStringList size = qEnvironmentVariable("HEADROOM_SCREENSHOT_SIZE", u"600x1000"_s).split(u'x');
        window->resize(size.value(0).toInt(), size.value(1).toInt());
        window->show();
        // Give HeadsetControl time to report the headset
        QTimer::singleShot(4000, window, [window]() {
            QMetaObject::invokeMethod(window,
                                      "screenshotSetup",
                                      Q_ARG(QVariant, qEnvironmentVariable("HEADROOM_SCREENSHOT_SCHEME", u"light"_s)),
                                      Q_ARG(QVariant, qEnvironmentVariable("HEADROOM_SCREENSHOT_SHOW")),
                                      Q_ARG(QVariant, qEnvironmentVariableIntValue("HEADROOM_SCREENSHOT_SCROLL")));
        });
        QTimer::singleShot(6500, window, [window, screenshotPath]() {
            window->grabWindow().save(screenshotPath);
            QCoreApplication::exit(0);
        });
    }

    return app.exec();
}
