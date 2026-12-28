#include <QCoreApplication>
#include "headsetkontrolconfig.h"
#include "packageformat.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QGuiApplication>
#include <QStyleHints>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <qapplicationstatic.h>

#include <KLocalizedString>

using namespace Qt::Literals::StringLiterals;

#ifdef Q_OS_WIN
#define PATH_ENV_SEP ";"_L1
#else
#define PATH_ENV_SEP ":"_L1
#endif

Q_APPLICATION_STATIC(HeadsetKontrolConfig, s_config, QCoreApplication::instance())

HeadsetKontrolConfig::HeadsetKontrolConfig(QObject *parent)
{
    setParent(parent);
    QJSEngine::setObjectOwnership(this, QJSEngine::CppOwnership);

    m_timer.setParent(this);
    m_timer.setInterval(1000);
    m_timer.setSingleShot(false);
    connect(&m_timer, &QTimer::timeout, this, [=]() {
        if (isSaveNeeded() || config()->isDirty()) {
            save();
        }
    });
    m_timer.start();

    connect(this, &HeadsetKontrolConfig::AutoStartChanged, this, &HeadsetKontrolConfig::checkAutoStart);

    // Light, dark, or whatever the system uses
    auto applyColorScheme = [this]() {
        const QString scheme = colorScheme();
        QGuiApplication::styleHints()->setColorScheme(scheme == "dark"_L1 ? Qt::ColorScheme::Dark
                                                      : scheme == "light"_L1 ? Qt::ColorScheme::Light
                                                                             : Qt::ColorScheme::Unknown);
    };
    connect(this, &HeadsetKontrolConfig::ColorSchemeChanged, this, applyColorScheme);
    applyColorScheme();

    if (executablePath().isEmpty()) {
        QTimer::singleShot(0, this, [&]() {
#ifndef HEADROOM_TESTING // the tests only ever use the fake, wherever a real one is installed
            // The HeadsetControl next to Headroom: in an AppImage, a Flatpak or the portable tarball
            const QFileInfo besideApp(QCoreApplication::applicationDirPath() + u"/headsetcontrol"_s);
            if (besideApp.isFile() && besideApp.isExecutable()) {
                setExecutablePath(besideApp.absoluteFilePath());
                qInfo() << i18nc("@info:shell", "Found HeadsetControl executable path: %1", executablePath());
                return;
            }
#ifdef HEADROOM_BUNDLED_HEADSETCONTROL
            // The HeadsetControl installed along with Headroom
            const QFileInfo bundled(QStringLiteral(HEADROOM_BUNDLED_HEADSETCONTROL));
            if (bundled.isFile() && bundled.isExecutable()) {
                setExecutablePath(bundled.absoluteFilePath());
                qInfo() << i18nc("@info:shell", "Found HeadsetControl executable path: %1", executablePath());
                return;
            }
#endif
#endif
            qInfo() << i18nc("@info:shell", "Empty HeadsetControl executable path. Attempting to auto-detect...");
#ifdef HEADROOM_TESTING
            const QString pathsString = QStringLiteral(HEADROOM_FAKEBIN_DIR);
#else
            auto pathsString = qEnvironmentVariable("PATH");
#endif
            if (pathsString.isEmpty()) {
                qInfo() << i18nc("@info:shell", "PATH environment variable is empty. Cannot auto-detect HeadsetControl executable path.");
            }

            auto paths = pathsString.split(PATH_ENV_SEP);
            for (const auto &path : std::as_const(paths)) {
                QDir dir(path);
                dir.setNameFilters({u"headsetcontrol"_s});

                auto entryList = dir.entryInfoList(QDir::Files | QDir::Executable);

                bool found = false;
                for (const auto &entry : std::as_const(entryList)) {
                    auto filePath = entry.canonicalFilePath();

                    QProcess process(this);
                    process.start(filePath, {u"--connected"_s});
                    auto finished = process.waitForFinished(500);
                    if (finished) {
                        auto reply = QString::fromUtf8(process.readAllStandardOutput()).simplified();
                        if (reply == u"true"_s) {
                            setExecutablePath(entryList.first().canonicalFilePath());
                            found = true;
                            qInfo() << i18nc("@info:shell", "Found HeadsetControl executable path: %1", executablePath());
                        }
                    }
                }

                if (found) {
                    break;
                }
            }

            // No headset is connected yet: take the first HeadsetControl on PATH
            // anyway, so the headset shows up as soon as it is plugged in
            if (executablePath().isEmpty()) {
                for (const auto &path : std::as_const(paths)) {
                    const QFileInfo candidate(QDir(path).filePath(u"headsetcontrol"_s));
                    if (candidate.isFile() && candidate.isExecutable()) {
                        setExecutablePath(candidate.canonicalFilePath());
                        qInfo() << i18nc("@info:shell", "Found HeadsetControl executable path: %1", executablePath());
                        break;
                    }
                }
            }
        });
    }

    QTimer::singleShot(0, this, &HeadsetKontrolConfig::checkAutoStart);
}

HeadsetKontrolConfig::~HeadsetKontrolConfig()
{
    m_timer.stop();
    if (isSaveNeeded() || config()->isDirty()) {
        save();
    }
}

HeadsetKontrolConfig *HeadsetKontrolConfig::create(QQmlEngine *, QJSEngine *engine)
{
    Q_UNUSED(engine)
    return instance();
}

KAboutData HeadsetKontrolConfig::aboutData() const
{
    return KAboutData::applicationData();
}

void HeadsetKontrolConfig::setExecutablePathUrl(const QUrl &url)
{
    setExecutablePath(url.toLocalFile());
}

HeadsetKontrolConfig *HeadsetKontrolConfig::instance()
{
    return s_config;
}

void HeadsetKontrolConfig::checkAutoStart()
{
    if (PackageFormat::isFlatpak()) {
        // A Flatpak asks the desktop's Background portal, which writes the autostart entry itself
        auto message = QDBusMessage::createMethodCall(u"org.freedesktop.portal.Desktop"_s,
                                                      u"/org/freedesktop/portal/desktop"_s,
                                                      u"org.freedesktop.portal.Background"_s,
                                                      u"RequestBackground"_s);
        const QVariantMap options{
            {u"reason"_s, i18nc("@info background portal", "Headroom starts with your computer to show the headset's battery and run the wheel.")},
            {u"autostart"_s, autoStart()},
            {u"commandline"_s, QStringList{u"headroom"_s}},
            {u"dbus-activatable"_s, false},
        };
        message << QString() << options;
        auto watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [](QDBusPendingCallWatcher *watcher) {
            watcher->deleteLater();
            const QDBusPendingReply<QDBusObjectPath> reply = *watcher;
            if (reply.isError())
                qWarning() << "Background portal:" << reply.error().message();
        });
        return;
    }

    static QString autoStartFileName = PackageFormat::desktopConfigDir() + u"/autostart/headroom.desktop"_s;
    if (autoStart()) {
        if (QFile::exists(autoStartFileName)) {
            QFile autoStartFile(autoStartFileName);
            autoStartFile.remove();
        }

        // An AppImage or Flatpak is started its own way, not as "headroom"
        QFile desktopFile(QStringLiteral(":/resources/headroom.desktop"));
        if (desktopFile.open(QIODevice::ReadOnly)) {
            QString entry = QString::fromUtf8(desktopFile.readAll());
            entry.replace(u"\nExec=headroom"_s, u"\nExec="_s + PackageFormat::launchCommand());
            QDir().mkpath(QFileInfo(autoStartFileName).absolutePath());
            QFile autoStartFile(autoStartFileName);
            if (autoStartFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
                autoStartFile.write(entry.toUtf8());
        }
    } else {
        QFile autoStartFile(autoStartFileName);
        if (autoStartFile.exists())
            autoStartFile.remove();
    }
}
