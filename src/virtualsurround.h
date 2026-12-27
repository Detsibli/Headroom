#ifndef VIRTUALSURROUND_H
#define VIRTUALSURROUND_H

#include <QCryptographicHash>
#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QUrl>
#include <QVariantList>

#include <functional>

class QFile;
class QNetworkAccessManager;
class QNetworkReply;
class QTemporaryDir;

/**
 * Shared parts of virtual 7.1 surround, built on PipeWire's filter-chain.
 *
 * Each headset gets its own surround output (see DeviceSurround), written as
 * one filter-chain config per headset in ~/.config/pipewire/filter-chain.conf.d/.
 * This singleton owns what they share: the list of sound profiles (HRIRs),
 * the HeSuVi downloader, the list of audio outputs and restarting the
 * filter-chain service.
 */
/**
 * Wraps a callback for requestRestart() or setDefaultSink() so it does nothing
 * once context is gone: a headset unplugged while PipeWire restarts or pactl
 * runs takes its surround and wheel with it.
 */
template<typename Callback>
std::function<void(bool)> guarded(QObject *context, Callback callback)
{
    return [context = QPointer<QObject>(context), callback = std::move(callback)](bool ok) mutable {
        if (context)
            callback(ok);
    };
}

class VirtualSurround : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged FINAL)
    Q_PROPERTY(QVariantList outputDevices READ outputDevices NOTIFY outputDevicesChanged FINAL)
    Q_PROPERTY(bool downloading READ downloading NOTIFY downloadingChanged FINAL)
    Q_PROPERTY(double downloadProgress READ downloadProgress NOTIFY downloadProgressChanged FINAL)
    Q_PROPERTY(QString downloadStatus READ downloadStatus NOTIFY downloadStatusChanged FINAL)
    Q_PROPERTY(QString downloadError READ downloadError NOTIFY downloadErrorChanged FINAL)
    Q_PROPERTY(int hesuviProfileCount READ hesuviProfileCount NOTIFY profilesChanged FINAL)

public:
    explicit VirtualSurround(QObject *parent = nullptr);

    static VirtualSurround *create(QQmlEngine *, QJSEngine *);
    static VirtualSurround *instance();

    bool busy() const;
    QVariantList profiles() const;
    QVariantList outputDevices() const;
    /** The audio outputs have been read at least once (a headset's output is known, if it has one). */
    bool outputDevicesRead() const;
    bool downloading() const;
    double downloadProgress() const;
    QString downloadStatus() const;
    QString downloadError() const;
    int hesuviProfileCount() const;

    Q_INVOKABLE void refresh();
    /** Copies a 14-channel HRIR into the profiles folder. Returns its new path, or an empty string. */
    Q_INVOKABLE QString importProfile(const QUrl &url);
    Q_INVOKABLE void openProfilesFolder();

    /**
     * Downloads the HeSuVi installer from SourceForge, checks its SHA-256,
     * and unpacks only its 14-channel HRIR .wav files (the installer is a
     * 7-Zip archive, read with KArchive). The installer is never run.
     */
    Q_INVOKABLE void downloadHesuvi();
    /** Starts the HeSuVi download once per session if no HeSuVi profiles are installed yet. */
    Q_INVOKABLE void ensureHesuviProfiles();
    Q_INVOKABLE void cancelDownload();

    // Used by DeviceSurround
    QString configFolder() const;
    QString resolveProfilePath(const QString &chosen, QString *error);
    bool writeSurroundConfig(const QString &path,
                             const QString &hrirPath,
                             const QString &sinkName,
                             const QString &outputNodeName,
                             const QString &description,
                             const QString &target,
                             QString *error);
    void requestRestart(std::function<void(bool ok)> done);
    void setDefaultSink(const QString &sink, int attempts, std::function<void(bool ok)> done = nullptr);
    QString findSinkFor(const QString &vendorId, const QString &productId) const;
    QString sinkDescription(const QString &sink) const;
    bool takeLegacySettings(QString *profile, bool *makeDefault);

Q_SIGNALS:
    void busyChanged();
    void profilesChanged();
    void outputDevicesChanged();
    void errorOccurred(const QString &error);
    void infoMessage(const QString &message);
    void downloadingChanged();
    void downloadProgressChanged();
    void downloadStatusChanged();
    void downloadErrorChanged();

private:
    QVariantList m_profiles;
    QVariantList m_outputDevices;
    bool m_outputDevicesRead = false;
    int m_hesuviProfileCount = 0;

    // filter-chain restarts, coalesced while one is running
    bool m_restarting = false;
    bool m_restartAgain = false;
    QList<std::function<void(bool)>> m_restartCallbacks;
    QList<std::function<void(bool)>> m_nextRestartCallbacks;

    // HeSuVi download
    QNetworkAccessManager *m_network = nullptr;
    QPointer<QNetworkReply> m_reply;
    QTemporaryDir *m_downloadDir = nullptr;
    QFile *m_downloadFile = nullptr;
    QCryptographicHash m_downloadHash{QCryptographicHash::Sha256};
    int m_urlIndex = 0;
    bool m_downloading = false;
    bool m_autoDownloadTried = false;
    bool m_cancelled = false;
    double m_downloadProgress = 0.0;
    QString m_downloadStatus;
    QString m_downloadError;

    void startRestart();
    void refreshProfiles();
    void refreshOutputDevices();

    QString profilesFolder() const;
    QString hesuviFolder() const;
    QString builtinProfilePath() const;
    QString legacyConfigPath() const;

    void startDownloadAttempt();
    void onDownloadFinished();
    void unpackHesuvi(const QString &installerPath);
    void finishDownload(const QString &error);
    void setDownloading(bool downloading);
    void setDownloadProgress(double progress);
    void setDownloadStatus(const QString &status);
    void setDownloadError(const QString &error);
};

#endif // VIRTUALSURROUND_H
