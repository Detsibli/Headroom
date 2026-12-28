#include "virtualsurround.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

#include <memory>
#include <qapplicationstatic.h>

#include <K7Zip>
#include <KArchiveDirectory>
#include <KArchiveFile>
#include <KLocalizedString>

#include "headsetkontrolconfig.h"
#include "hrirgenerator.h"
#include "packageformat.h"

using namespace Qt::Literals::StringLiterals;

Q_APPLICATION_STATIC(VirtualSurround, s_virtualSurround, QCoreApplication::instance())

namespace
{
// Written by earlier versions, when there was one surround output for everything
constexpr auto LegacyConfigFileName = "headsetkontrol-virtual-surround.conf"_L1;
constexpr auto BuiltinFileName = "builtin-spherical-head-v1.wav"_L1;
constexpr auto FilterChainService = "filter-chain.service"_L1;

// HeSuVi publishes its HRIRs only inside its Windows installer, which is a
// 7-Zip self-extracting archive. The checksum pins the exact file, so a
// changed or tampered download is refused. Mirrors are tried in order.
const QStringList HesuviUrls = {
    u"https://sourceforge.net/projects/hesuvi/files/HeSuVi_2.0.0.1.exe/download"_s,
    u"https://downloads.sourceforge.net/project/hesuvi/HeSuVi_2.0.0.1.exe"_s,
};
constexpr auto HesuviFileName = "HeSuVi_2.0.0.1.exe"_L1;
constexpr auto HesuviSha256 = "a31774714d8f7a87ae4fd5bdbaa4bfa294a808296bdcc9e9935da4b427a601ba"_L1;
constexpr auto HesuviHrirFolder = "HeSuVi/hrir"_L1;
constexpr char SevenZipSignature[] = {'7', 'z', '\xBC', '\xAF', '\x27', '\x1C'};

// Readable names for HeSuVi's file name prefixes. The file name is still
// shown in brackets, since several prefixes have variants (+, ++, 0, 1...).
QString hesuviDisplayName(const QString &stem)
{
    static const QList<std::pair<QString, QString>> names = {
        {u"atmos"_s, u"Dolby Atmos for Headphones"_s},
        {u"cmss_ent"_s, u"Creative CMSS-3D Entertainment"_s},
        {u"cmss_game"_s, u"Creative CMSS-3D Game"_s},
        {u"cmss_rx"_s, u"Creative CMSS-3D"_s},
        {u"dh"_s, u"Dolby Headphone"_s},
        {u"ds3d"_s, u"DirectSound3D"_s},
        {u"dtshx"_s, u"DTS Headphone:X"_s},
        {u"dvs"_s, u"Dolby Virtual Speaker"_s},
        {u"gsx"_s, u"Sennheiser GSX"_s},
        {u"nahimic"_s, u"Nahimic"_s},
        {u"oal"_s, u"OpenAL Soft"_s},
        {u"ooyh"_s, u"Out Of Your Head"_s},
        {u"sbx"_s, u"Creative SBX"_s},
        {u"sonic"_s, u"Windows Sonic"_s},
        {u"waves"_s, u"Waves Nx"_s},
    };
    for (const auto &[prefix, name] : names) {
        if (stem.startsWith(prefix))
            return u"%1 (%2)"_s.arg(name, stem);
    }
    return stem;
}

// Quotes a value for PipeWire's SPA-JSON config format
QString spaQuote(const QString &value)
{
    QString escaped = value;
    escaped.replace(u"\\"_s, u"\\\\"_s);
    escaped.replace(u"\""_s, u"\\\""_s);
    return u"\""_s + escaped + u"\""_s;
}

// The filter graph matches PipeWire's sink-virtual-surround-7.1-hesuvi.conf:
// every speaker channel is convolved with its HRIR pair and mixed to stereo.
// LFE is treated as the centre channel.
QString buildConfig(const QString &hrirPath, const QString &sinkName, const QString &outputNodeName, const QString &description, const QString &outputDevice)
{
    const QString file = spaQuote(hrirPath);
    auto conv = [&file](const char *name, int channel) {
        return u"                    { type = builtin label = convolver name = %1 config = { filename = %2 channel = %3 } }\n"_s.arg(QLatin1String(name),
                                                                                                                                 file)
            .arg(channel);
    };

    QString config;
    config += u"# Written by Headroom. Turn virtual surround off in the app to remove it.\n"_s;
    config += u"context.modules = [\n"_s;
    config += u"    { name = libpipewire-module-filter-chain\n"_s;
    config += u"        flags = [ nofail ]\n"_s;
    config += u"        args = {\n"_s;
    config += u"            node.description = %1\n"_s.arg(spaQuote(description));
    config += u"            media.name       = %1\n"_s.arg(spaQuote(description));
    config += u"            filter.graph = {\n"_s;
    config += u"                nodes = [\n"_s;
    for (const char *name : {"copyFL", "copyFR", "copyFC", "copyRL", "copyRR", "copySL", "copySR", "copyLFE"}) {
        config += u"                    { type = builtin label = copy name = %1 }\n"_s.arg(QLatin1String(name));
    }
    config += conv("convFL_L", 0);
    config += conv("convFL_R", 1);
    config += conv("convSL_L", 2);
    config += conv("convSL_R", 3);
    config += conv("convRL_L", 4);
    config += conv("convRL_R", 5);
    config += conv("convFC_L", 6);
    config += conv("convFR_R", 7);
    config += conv("convFR_L", 8);
    config += conv("convSR_R", 9);
    config += conv("convSR_L", 10);
    config += conv("convRR_R", 11);
    config += conv("convRR_L", 12);
    config += conv("convFC_R", 13);
    config += conv("convLFE_L", 6);
    config += conv("convLFE_R", 13);
    config += u"                    { type = builtin label = mixer name = mixL }\n"_s;
    config += u"                    { type = builtin label = mixer name = mixR }\n"_s;
    config += u"                ]\n"_s;
    config += u"                links = [\n"_s;

    const QList<std::pair<const char *, const char *>> inputLinks = {
        {"copyFL", "convFL_L"},
        {"copyFL", "convFL_R"},
        {"copySL", "convSL_L"},
        {"copySL", "convSL_R"},
        {"copyRL", "convRL_L"},
        {"copyRL", "convRL_R"},
        {"copyFC", "convFC_L"},
        {"copyFR", "convFR_R"},
        {"copyFR", "convFR_L"},
        {"copySR", "convSR_R"},
        {"copySR", "convSR_L"},
        {"copyRR", "convRR_R"},
        {"copyRR", "convRR_L"},
        {"copyFC", "convFC_R"},
        {"copyLFE", "convLFE_L"},
        {"copyLFE", "convLFE_R"},
    };
    for (const auto &[from, to] : inputLinks) {
        config += u"                    { output = \"%1:Out\" input = \"%2:In\" }\n"_s.arg(QLatin1String(from), QLatin1String(to));
    }

    const QList<std::pair<const char *, const char *>> outputLinks = {
        {"convFL_L", "mixL:In 1"},
        {"convFL_R", "mixR:In 1"},
        {"convSL_L", "mixL:In 2"},
        {"convSL_R", "mixR:In 2"},
        {"convRL_L", "mixL:In 3"},
        {"convRL_R", "mixR:In 3"},
        {"convFC_L", "mixL:In 4"},
        {"convFC_R", "mixR:In 4"},
        {"convFR_R", "mixR:In 5"},
        {"convFR_L", "mixL:In 5"},
        {"convSR_R", "mixR:In 6"},
        {"convSR_L", "mixL:In 6"},
        {"convRR_R", "mixR:In 7"},
        {"convRR_L", "mixL:In 7"},
        {"convLFE_R", "mixR:In 8"},
        {"convLFE_L", "mixL:In 8"},
    };
    for (const auto &[from, to] : outputLinks) {
        config += u"                    { output = \"%1:Out\" input = \"%2\" }\n"_s.arg(QLatin1String(from), QLatin1String(to));
    }

    config += u"                ]\n"_s;
    config += u"                inputs  = [ \"copyFL:In\" \"copyFR:In\" \"copyFC:In\" \"copyLFE:In\" \"copyRL:In\" \"copyRR:In\" \"copySL:In\" \"copySR:In\" ]\n"_s;
    config += u"                outputs = [ \"mixL:Out\" \"mixR:Out\" ]\n"_s;
    config += u"            }\n"_s;
    config += u"            capture.props = {\n"_s;
    config += u"                node.name      = %1\n"_s.arg(spaQuote(sinkName));
    config += u"                media.class    = Audio/Sink\n"_s;
    config += u"                audio.channels = 8\n"_s;
    config += u"                audio.position = [ FL FR FC LFE RL RR SL SR ]\n"_s;
    config += u"            }\n"_s;
    config += u"            playback.props = {\n"_s;
    config += u"                node.name      = %1\n"_s.arg(spaQuote(outputNodeName));
    config += u"                node.passive   = true\n"_s;
    config += u"                audio.channels = 2\n"_s;
    config += u"                audio.position = [ FL FR ]\n"_s;
    if (!outputDevice.isEmpty()) {
        config += u"                target.object  = %1\n"_s.arg(spaQuote(outputDevice));
    }
    config += u"            }\n"_s;
    config += u"        }\n"_s;
    config += u"    }\n"_s;
    config += u"]\n"_s;
    return config;
}

}

VirtualSurround::VirtualSurround(QObject *parent)
    : QObject{parent}
    , m_network{new QNetworkAccessManager(this)}
{
    QJSEngine::setObjectOwnership(this, QJSEngine::CppOwnership);
    m_network->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
    refreshProfiles();
    refreshOutputDevices();
}

VirtualSurround *VirtualSurround::create(QQmlEngine *, QJSEngine *)
{
    return instance();
}

VirtualSurround *VirtualSurround::instance()
{
    return s_virtualSurround;
}

bool VirtualSurround::busy() const
{
    return m_restarting;
}

QVariantList VirtualSurround::profiles() const
{
    return m_profiles;
}

QVariantList VirtualSurround::outputDevices() const
{
    return m_outputDevices;
}

bool VirtualSurround::downloading() const
{
    return m_downloading;
}

double VirtualSurround::downloadProgress() const
{
    return m_downloadProgress;
}

QString VirtualSurround::downloadStatus() const
{
    return m_downloadStatus;
}

QString VirtualSurround::downloadError() const
{
    return m_downloadError;
}

int VirtualSurround::hesuviProfileCount() const
{
    return m_hesuviProfileCount;
}

void VirtualSurround::refresh()
{
    refreshProfiles();
    refreshOutputDevices();
}

QString VirtualSurround::importProfile(const QUrl &url)
{
    const QString source = url.toLocalFile();
    const int channels = HrirGenerator::wavChannelCount(source);
    if (channels != HrirGenerator::HesuviChannels) {
        Q_EMIT errorOccurred(i18nc("@info",
                                   "%1 is not a 14-channel HeSuVi HRIR file (found %2 channels).",
                                   QFileInfo(source).fileName(),
                                   channels < 0 ? i18nc("@info no channels found", "no") : QString::number(channels)));
        return QString();
    }

    QDir().mkpath(profilesFolder());
    const QString destination = QDir(profilesFolder()).filePath(QFileInfo(source).fileName());
    if (QFileInfo(source).canonicalFilePath() != QFileInfo(destination).canonicalFilePath()) {
        QFile::remove(destination);
        if (!QFile::copy(source, destination)) {
            Q_EMIT errorOccurred(i18nc("@info", "Could not copy %1 to %2.", source, destination));
            return QString();
        }
    }

    refreshProfiles();
    Q_EMIT infoMessage(i18nc("@info", "Imported %1.", QFileInfo(destination).fileName()));
    return destination;
}

void VirtualSurround::openProfilesFolder()
{
    QDir().mkpath(profilesFolder());
    QDesktopServices::openUrl(QUrl::fromLocalFile(profilesFolder()));
}

// ---------------------------------------------------------------------------
// Profiles and outputs

void VirtualSurround::refreshProfiles()
{
    QVariantList list;
    list.append(QVariantMap{
        {u"display"_s, i18nc("@item:inlistbox", "Built-in (simple head model)")},
        {u"value"_s, QString()},
    });

    const auto hesuviFiles = QDir(hesuviFolder()).entryInfoList({u"*.wav"_s}, QDir::Files, QDir::Name);
    QList<std::pair<QString, QString>> hesuvi;
    for (const auto &file : hesuviFiles) {
        hesuvi.append({hesuviDisplayName(file.completeBaseName()), file.absoluteFilePath()});
    }
    std::sort(hesuvi.begin(), hesuvi.end(), [](const auto &a, const auto &b) {
        return QString::localeAwareCompare(a.first, b.first) < 0;
    });
    for (const auto &[display, path] : std::as_const(hesuvi)) {
        list.append(QVariantMap{{u"display"_s, display}, {u"value"_s, path}});
    }

    const auto files = QDir(profilesFolder()).entryInfoList({u"*.wav"_s, u"*.WAV"_s}, QDir::Files, QDir::Name);
    for (const auto &file : files) {
        list.append(QVariantMap{
            {u"display"_s, i18nc("@item:inlistbox imported profile", "%1 (imported)", file.completeBaseName())},
            {u"value"_s, file.absoluteFilePath()},
        });
    }

    const int count = int(hesuvi.size());
    if (m_profiles == list && m_hesuviProfileCount == count)
        return;
    m_profiles = list;
    m_hesuviProfileCount = count;
    Q_EMIT profilesChanged();
}

void VirtualSurround::refreshOutputDevices()
{
    auto process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process](int exitCode, QProcess::ExitStatus status) {
        process->deleteLater();

        QVariantList list;
        list.append(QVariantMap{
            {u"display"_s, i18nc("@item:inlistbox", "Automatic (this headset)")},
            {u"value"_s, QString()},
        });

        if (status == QProcess::NormalExit && exitCode == 0) {
            const auto sinks = QJsonDocument::fromJson(process->readAllStandardOutput()).array();
            for (const auto &value : sinks) {
                const auto sink = value.toObject();
                const auto properties = sink.value(u"properties"_s).toObject();
                const QString name = sink.value(u"name"_s).toString();
                // Skip Headroom's own outputs (surround, Game and Chat)
                if (name.isEmpty() || name.startsWith(u"effect_input."_s) || name.startsWith(u"headsetkontrol-"_s))
                    continue;
                list.append(QVariantMap{
                    {u"display"_s, sink.value(u"description"_s).toString(name)},
                    {u"value"_s, name},
                    {u"vendorId"_s, properties.value(u"device.vendor.id"_s).toString()},
                    {u"productId"_s, properties.value(u"device.product.id"_s).toString()},
                });
            }
        }

        // The first time counts even with nothing new: what waited for it can go on
        if (m_outputDevices == list && m_outputDevicesRead)
            return;
        m_outputDevices = list;
        m_outputDevicesRead = true;
        Q_EMIT outputDevicesChanged();
    });
    process->start(u"pactl"_s, {u"-f"_s, u"json"_s, u"list"_s, u"sinks"_s});
}

bool VirtualSurround::outputDevicesRead() const
{
    return m_outputDevicesRead;
}

QString VirtualSurround::findSinkFor(const QString &vendorId, const QString &productId) const
{
    if (vendorId.isEmpty() || productId.isEmpty())
        return QString();

    for (const auto &value : m_outputDevices) {
        const auto sink = value.toMap();
        if (sink.value(u"vendorId"_s).toString().compare(vendorId, Qt::CaseInsensitive) == 0
            && sink.value(u"productId"_s).toString().compare(productId, Qt::CaseInsensitive) == 0) {
            return sink.value(u"value"_s).toString();
        }
    }
    return QString();
}

QString VirtualSurround::sinkDescription(const QString &sink) const
{
    for (const auto &value : m_outputDevices) {
        const auto map = value.toMap();
        if (map.value(u"value"_s).toString() == sink)
            return map.value(u"display"_s).toString();
    }
    return sink;
}

QString VirtualSurround::configFolder() const
{
    return PackageFormat::desktopConfigDir() + u"/pipewire/filter-chain.conf.d"_s;
}

QString VirtualSurround::legacyConfigPath() const
{
    return configFolder() + u"/"_s + LegacyConfigFileName;
}

QString VirtualSurround::profilesFolder() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/hrir"_s;
}

QString VirtualSurround::hesuviFolder() const
{
    return profilesFolder() + u"/hesuvi"_s;
}

QString VirtualSurround::builtinProfilePath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/builtin/"_s + BuiltinFileName;
}

QString VirtualSurround::resolveProfilePath(const QString &chosen, QString *error)
{
    if (!chosen.isEmpty()) {
        if (HrirGenerator::wavChannelCount(chosen) == HrirGenerator::HesuviChannels)
            return chosen;
        *error = i18nc("@info", "The surround profile %1 is missing or not a 14-channel HRIR file.", QFileInfo(chosen).fileName());
        return QString();
    }

    const QString builtin = builtinProfilePath();
    if (!QFile::exists(builtin)) {
        QDir().mkpath(QFileInfo(builtin).absolutePath());
        if (!HrirGenerator::writeSphericalHeadHrir(builtin, error))
            return QString();
    }
    return builtin;
}

bool VirtualSurround::writeSurroundConfig(const QString &path,
                                          const QString &hrirPath,
                                          const QString &sinkName,
                                          const QString &outputNodeName,
                                          const QString &description,
                                          const QString &target,
                                          QString *error)
{
    QDir().mkpath(QFileInfo(path).absolutePath());

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        *error = i18nc("@info", "Could not write %1: %2", path, file.errorString());
        return false;
    }
    file.write(buildConfig(hrirPath, sinkName, outputNodeName, description, target).toUtf8());
    if (!file.commit()) {
        *error = i18nc("@info", "Could not write %1: %2", path, file.errorString());
        return false;
    }
    return true;
}

bool VirtualSurround::takeLegacySettings(QString *profile, bool *makeDefault)
{
    if (!QFile::exists(legacyConfigPath()))
        return false;

    QFile::remove(legacyConfigPath());
    *profile = HeadsetKontrolConfig::instance()->surroundProfile();
    *makeDefault = HeadsetKontrolConfig::instance()->surroundMakeDefault();
    return true;
}

// ---------------------------------------------------------------------------
// filter-chain service

void VirtualSurround::requestRestart(std::function<void(bool ok)> done)
{
    if (m_restarting) {
        // A restart is already running and may have read the old config
        m_restartAgain = true;
        m_nextRestartCallbacks.append(done);
        return;
    }
    m_restartCallbacks.append(done);
    startRestart();
}

void VirtualSurround::startRestart()
{
    m_restarting = true;
    Q_EMIT busyChanged();

    auto process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);

    // A crash reports both an error and the end: only the first counts
    auto finish = [this, process, finished = std::make_shared<bool>(false)](bool ok, const QString &error) {
        if (std::exchange(*finished, true))
            return;
        process->deleteLater();
        if (!ok)
            Q_EMIT errorOccurred(error);
        else
            refreshOutputDevices();

        const auto callbacks = std::exchange(m_restartCallbacks, {});
        for (const auto &callback : callbacks) {
            if (callback)
                callback(ok);
        }

        if (m_restartAgain) {
            m_restartAgain = false;
            m_restartCallbacks = std::exchange(m_nextRestartCallbacks, {});
            startRestart();
            return;
        }
        m_restarting = false;
        Q_EMIT busyChanged();
    };

    connect(process, &QProcess::finished, this, [process, finish](int exitCode, QProcess::ExitStatus status) {
        if (status != QProcess::NormalExit || exitCode != 0) {
            finish(false, i18nc("@info", "Could not restart PipeWire's filter-chain service: %1", QString::fromUtf8(process->readAll()).trimmed()));
        } else {
            finish(true, QString());
        }
    });
    connect(process, &QProcess::errorOccurred, this, [process, finish](QProcess::ProcessError) {
        if (process->state() == QProcess::NotRunning)
            finish(false, i18nc("@info", "Could not run systemctl: %1", process->errorString()));
    });

    if (PackageFormat::isFlatpak()) {
        // No systemctl in the sandbox: ask the user's systemd over D-Bus
        auto call = [](const QString &method, const QVariantList &arguments) {
            auto message = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s,
                                                          u"/org/freedesktop/systemd1"_s,
                                                          u"org.freedesktop.systemd1.Manager"_s,
                                                          method);
            message.setArguments(arguments);
            return QDBusConnection::sessionBus().asyncCall(message);
        };
        auto enable = new QDBusPendingCallWatcher(call(u"EnableUnitFiles"_s, {QStringList{QString(FilterChainService)}, false, true}), this);
        connect(enable, &QDBusPendingCallWatcher::finished, this, [this, call, finish](QDBusPendingCallWatcher *enableWatcher) {
            enableWatcher->deleteLater();
            // Restarting also starts it if it was stopped, and reloads the configs
            auto restart = new QDBusPendingCallWatcher(call(u"RestartUnit"_s, {QString(FilterChainService), u"replace"_s}), this);
            connect(restart, &QDBusPendingCallWatcher::finished, this, [finish](QDBusPendingCallWatcher *restartWatcher) {
                restartWatcher->deleteLater();
                const QDBusPendingReply<QDBusObjectPath> reply = *restartWatcher;
                finish(!reply.isError(), i18nc("@info", "Could not restart PipeWire's filter-chain service: %1", reply.error().message()));
            });
        });
        return;
    }

    // enable --now also starts it if it was stopped; restart reloads the configs
    process->start(u"sh"_s, {u"-c"_s, u"systemctl --user enable --now %1 && systemctl --user restart %1"_s.arg(FilterChainService)});
}

void VirtualSurround::setDefaultSink(const QString &sink, int attempts, std::function<void(bool ok)> done)
{
    auto process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process, sink, attempts, done](int exitCode, QProcess::ExitStatus status) {
        process->deleteLater();
        const bool ok = status == QProcess::NormalExit && exitCode == 0;
        if (!ok && attempts > 1) {
            // A new node takes a moment to appear after a restart
            QTimer::singleShot(300, this, [this, sink, attempts, done]() {
                setDefaultSink(sink, attempts - 1, done);
            });
            return;
        }
        if (done)
            done(ok);
    });
    // No pactl at all: finished never comes
    connect(process, &QProcess::errorOccurred, this, [process, done](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        if (done)
            done(false);
    });
    process->start(u"pactl"_s, {u"set-default-sink"_s, sink});
}

// ---------------------------------------------------------------------------
// HeSuVi download

void VirtualSurround::ensureHesuviProfiles()
{
    if (m_hesuviProfileCount > 0 || m_downloading || m_autoDownloadTried)
        return;
    m_autoDownloadTried = true;
    downloadHesuvi();
}

void VirtualSurround::downloadHesuvi()
{
    if (m_downloading)
        return;

    setDownloadError(QString());

    delete m_downloadDir;
    m_downloadDir = new QTemporaryDir();
    if (!m_downloadDir->isValid()) {
        finishDownload(i18nc("@info", "Could not create a temporary folder: %1", m_downloadDir->errorString()));
        return;
    }

    m_cancelled = false;
    m_urlIndex = 0;
    setDownloading(true);
    startDownloadAttempt();
}

void VirtualSurround::startDownloadAttempt()
{
    delete m_downloadFile;
    m_downloadFile = new QFile(m_downloadDir->filePath(HesuviFileName));
    if (!m_downloadFile->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        finishDownload(i18nc("@info", "Could not write %1: %2", m_downloadFile->fileName(), m_downloadFile->errorString()));
        return;
    }
    m_downloadHash.reset();

    setDownloadProgress(0.0);
    setDownloadStatus(i18nc("@info:progress", "Downloading HeSuVi profiles…"));

    QNetworkRequest request{QUrl(HesuviUrls.at(m_urlIndex))};
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Headroom"_s);
    request.setTransferTimeout(30000);
    m_reply = m_network->get(request);

    connect(m_reply, &QNetworkReply::readyRead, this, [this]() {
        const QByteArray data = m_reply->readAll();
        m_downloadHash.addData(data);
        m_downloadFile->write(data);
    });
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        if (total > 0) {
            setDownloadProgress(0.85 * double(received) / double(total));
            setDownloadStatus(i18nc("@info:progress", "Downloading HeSuVi profiles: %1 of %2 MB", received / (1024 * 1024), total / (1024 * 1024)));
        }
    });
    connect(m_reply, &QNetworkReply::finished, this, &VirtualSurround::onDownloadFinished);
}

void VirtualSurround::cancelDownload()
{
    m_cancelled = true;
    if (m_reply)
        m_reply->abort();
}

void VirtualSurround::onDownloadFinished()
{
    m_reply->deleteLater();
    const QByteArray rest = m_reply->readAll();
    m_downloadHash.addData(rest);
    m_downloadFile->write(rest);
    m_downloadFile->close();

    if (m_cancelled) {
        finishDownload(QString());
        return;
    }

    QString problem;
    if (m_reply->error() != QNetworkReply::NoError) {
        problem = m_reply->errorString();
    } else if (QString::fromLatin1(m_downloadHash.result().toHex()) != HesuviSha256) {
        problem = i18nc("@info", "the file was not the expected HeSuVi 2.0.0.1 installer (checksum mismatch)");
    }

    if (!problem.isEmpty()) {
        if (m_urlIndex + 1 < HesuviUrls.size()) {
            ++m_urlIndex; // try the next mirror
            startDownloadAttempt();
            return;
        }
        finishDownload(i18nc("@info", "Could not download HeSuVi: %1", problem));
        return;
    }

    unpackHesuvi(m_downloadFile->fileName());
}

void VirtualSurround::unpackHesuvi(const QString &installerPath)
{
    setDownloadProgress(0.9);
    setDownloadStatus(i18nc("@info:progress", "Unpacking surround profiles…"));

    // The installer is a Windows program with a 7-Zip archive appended.
    // Copy the archive part out so KArchive can read it.
    QFile installer(installerPath);
    if (!installer.open(QIODevice::ReadOnly)) {
        finishDownload(i18nc("@info", "Could not read %1.", installerPath));
        return;
    }
    const QByteArray data = installer.readAll();
    installer.close();

    const qsizetype offset = data.indexOf(QByteArray(SevenZipSignature, sizeof(SevenZipSignature)));
    if (offset < 0) {
        finishDownload(i18nc("@info", "The HeSuVi download does not contain a 7-Zip archive."));
        return;
    }

    const QString archivePath = m_downloadDir->filePath(u"hesuvi.7z"_s);
    {
        QFile archiveFile(archivePath);
        if (!archiveFile.open(QIODevice::WriteOnly) || archiveFile.write(data.mid(offset)) != data.size() - offset) {
            finishDownload(i18nc("@info", "Could not write %1.", archivePath));
            return;
        }
    }

    K7Zip archive(archivePath);
    if (!archive.open(QIODevice::ReadOnly)) {
        finishDownload(i18nc("@info", "Could not open the HeSuVi archive: %1", archive.errorString()));
        return;
    }

    const auto *entry = archive.directory()->entry(HesuviHrirFolder);
    if (!entry || !entry->isDirectory()) {
        finishDownload(i18nc("@info", "The HeSuVi archive has no profiles folder."));
        return;
    }

    const QString destination = hesuviFolder();
    QDir().mkpath(destination);

    // Only the top-level 48 kHz files. HeSuVi also ships 7-channel files
    // ("*-.wav" and a few others) in a different layout, which the PipeWire
    // graph cannot use, so those are skipped.
    const auto *folder = static_cast<const KArchiveDirectory *>(entry);
    int installed = 0;
    for (const QString &name : folder->entries()) {
        const auto *child = folder->entry(name);
        if (!child->isFile() || !name.endsWith(u".wav"_s, Qt::CaseInsensitive))
            continue;

        const QString target = QDir(destination).filePath(name);
        QSaveFile out(target);
        if (!out.open(QIODevice::WriteOnly))
            continue;
        out.write(static_cast<const KArchiveFile *>(child)->data());
        if (!out.commit())
            continue;

        if (HrirGenerator::wavChannelCount(target) == HrirGenerator::HesuviChannels)
            ++installed;
        else
            QFile::remove(target);
    }

    if (installed == 0) {
        finishDownload(i18nc("@info", "No usable surround profiles were found in the HeSuVi download."));
        return;
    }

    refreshProfiles();
    setDownloadProgress(1.0);
    finishDownload(QString());
    Q_EMIT infoMessage(i18ncp("@info", "Added %1 HeSuVi surround profile.", "Added %1 HeSuVi surround profiles.", installed));
}

void VirtualSurround::finishDownload(const QString &error)
{
    delete m_downloadFile;
    m_downloadFile = nullptr;
    delete m_downloadDir; // removes the installer and the archive copy
    m_downloadDir = nullptr;

    setDownloadStatus(QString());
    setDownloading(false);
    setDownloadError(error);
    if (!error.isEmpty())
        Q_EMIT errorOccurred(error);
}

void VirtualSurround::setDownloading(bool downloading)
{
    if (m_downloading == downloading)
        return;
    m_downloading = downloading;
    Q_EMIT downloadingChanged();
}

void VirtualSurround::setDownloadProgress(double progress)
{
    if (qFuzzyCompare(m_downloadProgress, progress))
        return;
    m_downloadProgress = progress;
    Q_EMIT downloadProgressChanged();
}

void VirtualSurround::setDownloadStatus(const QString &status)
{
    if (m_downloadStatus == status)
        return;
    m_downloadStatus = status;
    Q_EMIT downloadStatusChanged();
}

void VirtualSurround::setDownloadError(const QString &error)
{
    if (m_downloadError == error)
        return;
    m_downloadError = error;
    Q_EMIT downloadErrorChanged();
}
