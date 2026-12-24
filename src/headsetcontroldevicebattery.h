#ifndef HEADSETCONTROLDEVICEBATTERY_H
#define HEADSETCONTROLDEVICEBATTERY_H

#include <QQmlEngine>

class HeadsetControlDevice;
class HeadsetControlDeviceBattery : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(DeviceBattery)
    QML_UNCREATABLE("")

    Q_PROPERTY(Status status READ status NOTIFY statusChanged FINAL)
    Q_PROPERTY(int level READ level NOTIFY levelChanged FINAL)
    /** Minutes until empty, or until full while charging; -1 when not known. */
    Q_PROPERTY(int minutesLeft READ minutesLeft NOTIFY minutesLeftChanged FINAL)
    /** "About 9 h 40 min left", "Full in about 1 h 20 min", or empty when not known. */
    Q_PROPERTY(QString timeLeftText READ timeLeftText NOTIFY minutesLeftChanged FINAL)
public:
    enum Status {
        Available,
        Unavailable,
        Charging,
        HidError,
        Timeout
    };
    Q_ENUM(Status)

    explicit HeadsetControlDeviceBattery(HeadsetControlDevice *parent);
    ~HeadsetControlDeviceBattery();

    Status status() const;
    int level() const;
    int minutesLeft() const;
    QString timeLeftText() const;
    /** A rounded duration such as "9 h 40 min" or "45 min". */
    static QString formatMinutes(int minutes);

#ifdef HEADROOM_TESTING
    /** Tests move the clock forward instead of waiting hours for an estimate. */
    static qint64 &testClockOffset();
#endif

    void update(const QVariantHash &hash);
    QString batteryIconName() const;

Q_SIGNALS:
    void statusChanged();
    void levelChanged();
    void minutesLeftChanged();

private:
    HeadsetControlDevice *m_device;
    Status m_status = Unavailable;
    int m_level;
    int m_lastNotifyLevel;
    int m_minutesLeft = -1;
    // A 10% step worth a notification (when those are on), sent once the
    // time left is known too
    bool m_notifyPending = false;

    // Each alert comes once, until the level has moved back past it
    bool m_lowAlerted = false;
    bool m_criticalAlerted = false;
    bool m_fullAlerted = false;
    bool m_haveReading = false;

    void checkAlerts();
    void sendAlert(const QString &event, const QString &title, const QString &text, const QString &iconName, bool critical = false);
    QString deviceName() const;

    // Levels seen while charging, or while not, for an estimate when the
    // headset gives none: (time in ms since the epoch, level)
    QList<QPair<qint64, int>> m_samples;
    bool m_samplesCharging = false;

    void setMinutesLeft(int minutes);
    /** From how fast the level has been changing, or -1 with too little to go on. */
    int estimateMinutesLeft();

    void setStatus(const QString &newStatus);
    void setLevel(int newLevel);
    void notify();
};

#endif // HEADSETCONTROLDEVICEBATTERY_H
