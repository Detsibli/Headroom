#ifndef DEVICESURROUND_H
#define DEVICESURROUND_H

#include <QObject>
#include <QQmlEngine>

class HeadsetControlDevice;

/**
 * Virtual surround settings for one headset.
 *
 * Every headset gets its own 8-channel "<name> Virtual Surround" output,
 * with its own sound profile, that plays into that headset's own audio
 * output. The headset's output is found by matching its USB vendor and
 * product IDs, and can be overridden.
 */
class DeviceSurround : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(DeviceSurround)
    QML_UNCREATABLE("Owned by Device")

    Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged FINAL)
    Q_PROPERTY(QString profile READ profile WRITE setProfile NOTIFY profileChanged FINAL)
    Q_PROPERTY(QString outputDevice READ outputDevice WRITE setOutputDevice NOTIFY outputDeviceChanged FINAL)
    Q_PROPERTY(bool makeDefault READ makeDefault WRITE setMakeDefault NOTIFY makeDefaultChanged FINAL)
    Q_PROPERTY(QString detectedOutput READ detectedOutput NOTIFY detectedOutputChanged FINAL)
    Q_PROPERTY(QString detectedOutputName READ detectedOutputName NOTIFY detectedOutputChanged FINAL)
    Q_PROPERTY(QString surroundName READ surroundName NOTIFY surroundNameChanged FINAL)

public:
    explicit DeviceSurround(HeadsetControlDevice *device);

    bool enabled() const;

    QString profile() const;
    void setProfile(const QString &profile);

    QString outputDevice() const;
    void setOutputDevice(const QString &outputDevice);

    bool makeDefault() const;
    void setMakeDefault(bool makeDefault);

    QString detectedOutput() const;
    QString detectedOutputName() const;
    QString surroundName() const;

    Q_INVOKABLE void setEnabled(bool enabled);

    // Used by DeviceWheel
    QString key() const;
    QString sinkName() const;
    /** The headset output that surround plays into: chosen by the user, or found. */
    QString target() const;

Q_SIGNALS:
    void enabledChanged();
    void profileChanged();
    void outputDeviceChanged();
    void makeDefaultChanged();
    void detectedOutputChanged();
    void surroundNameChanged();
    void errorOccurred(const QString &error);
    void infoMessage(const QString &message);

private:
    HeadsetControlDevice *m_device;
    QString m_lastDetectedOutput;

    QString configPath() const;
    QString outputNodeName() const;

    /** False while the wheel is a Game/Chat dial, which keeps Game as the default output. */
    bool mayChangeDefault() const;

    void apply();
    void remove();
    void onIdsChanged();
    void tryMigrateLegacy();

    QVariant readSetting(const QString &name, const QVariant &defaultValue) const;
    void writeSetting(const QString &name, const QVariant &value);
};

#endif // DEVICESURROUND_H
