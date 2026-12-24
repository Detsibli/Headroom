#pragma once

#include <QCoreApplication>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QString>

// How Headroom was installed. AppImages and Flatpaks run in their own folder
// tree: the desktop around them can't see their icons or run "headroom".
namespace PackageFormat
{
inline bool isAppImage()
{
    return qEnvironmentVariableIsSet("APPIMAGE");
}

inline bool isFlatpak()
{
#ifdef HEADROOM_TESTING
    // Tests can't create /.flatpak-info: they ask for the Flatpak paths this way
    if (qEnvironmentVariableIsSet("HEADROOM_TEST_FLATPAK"))
        return true;
#endif
    return QFile::exists(QStringLiteral("/.flatpak-info"));
}

// The portable tarball: an unpacked AppImage, started by its AppRun
inline QString portableAppRun()
{
    if (isAppImage())
        return QString();
    const QFileInfo appRun(QCoreApplication::applicationDirPath() + QStringLiteral("/../../AppRun"));
    return appRun.exists() ? appRun.canonicalFilePath() : QString();
}

inline bool isSelfContained()
{
    return isAppImage() || isFlatpak() || !portableAppRun().isEmpty();
}

// The desktop's own config folder, which PipeWire and autostart read. A Flatpak's
// usual config folder is its own, inside ~/.var/app.
inline QString desktopConfigDir()
{
    if (isFlatpak())
        return qEnvironmentVariable("HOST_XDG_CONFIG_HOME", QDir::homePath() + QStringLiteral("/.config"));
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
}

// The command the desktop runs to start this Headroom
inline QString launchCommand()
{
    if (isAppImage())
        return u'"' + qEnvironmentVariable("APPIMAGE") + u'"';
    if (const QString appRun = portableAppRun(); !appRun.isEmpty())
        return u'"' + appRun + u'"';
    if (isFlatpak())
        return QStringLiteral("flatpak run ") + qEnvironmentVariable("FLATPAK_ID", QStringLiteral("io.github.detsibli.Headroom"));
    return QStringLiteral("headroom");
}
}
