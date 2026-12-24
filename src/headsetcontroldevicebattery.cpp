#include "headsetcontroldevicebattery.h"

#include <QDateTime>

#include <KLocalizedString>
#include <KNotification>

#include "headsetcontroldevice.h"
#include "headsetkontrolconfig.h"

using namespace Qt::Literals::StringLiterals;

HeadsetControlDeviceBattery::HeadsetControlDeviceBattery(HeadsetControlDevice *parent)
    : QObject{parent}
    , m_device{parent}
    , m_level{-1}
    , m_lastNotifyLevel{-1}
{
}

HeadsetControlDeviceBattery::~HeadsetControlDeviceBattery()
{
}

HeadsetControlDeviceBattery::Status HeadsetControlDeviceBattery::status() const
{
    return m_status;
}

void HeadsetControlDeviceBattery::setStatus(const QString &newStatus)
{
    Status stat = Unavailable;
    if (newStatus == u"BATTERY_CHARGING"_s) {
        stat = Charging;
    } else if (newStatus == u"BATTERY_AVAILABLE"_s) {
        stat = Available;
    } else if (newStatus == u"BATTERY_HIDERROR"_s) {
        stat = HidError;
    } else if (newStatus == u"BATTERY_TIMEOUT"_s) {
        stat = Timeout;
    }

    if (m_status == stat)
        return;
    m_status = stat;
    Q_EMIT statusChanged();
}

int HeadsetControlDeviceBattery::level() const
{
    return m_level;
}

void HeadsetControlDeviceBattery::update(const QVariantHash &hash)
{
    setStatus(hash.value(u"status"_s, QString()).toString());
    setLevel(hash.value(u"level"_s, -1).toInt());

    if (status() != Available && status() != Charging) {
        m_samples.clear();
        setMinutesLeft(-1);
    } else {
        // The headset's own estimate, when it gives one
        const QString reported = status() == Charging ? u"time_to_full_min"_s : u"time_to_empty_min"_s;
        const int minutes = hash.value(reported, -1).toInt();
        const int estimate = estimateMinutesLeft();
        setMinutesLeft(minutes > 0 ? minutes : estimate);
    }

    checkAlerts();
    if (std::exchange(m_notifyPending, false) && HeadsetKontrolConfig::instance()->regularBatteryUpdates())
        notify();
}

void HeadsetControlDeviceBattery::checkAlerts()
{
    if (m_level < 0 || (status() != Available && status() != Charging))
        return;
    auto config = HeadsetKontrolConfig::instance();
    const bool firstReading = !std::exchange(m_haveReading, true);

    if (status() == Charging) {
        m_lowAlerted = m_criticalAlerted = false;
        if (m_level < 95)
            m_fullAlerted = false;
        if (m_level >= 100 && !m_fullAlerted) {
            m_fullAlerted = true;
            // Already full when Headroom starts: nothing new to say
            if (config->fullChargeAlert() && !firstReading)
                sendAlert(u"batteryFull"_s,
                          i18nc("@title:notification", "%1 Is Charged", deviceName()),
                          i18nc("@info", "The battery is full. You can unplug it."),
                          u"battery-full-charged"_s);
        }
        return;
    }

    if (m_level < 95)
        m_fullAlerted = false;
    const int low = config->lowBatteryLevel();
    if (m_level > low + 3)
        m_lowAlerted = false;
    if (m_level > 8)
        m_criticalAlerted = false;
    if (!config->lowBatteryAlert())
        return;

    const QString left = timeLeftText();
    if (m_level <= 5 && !m_criticalAlerted) {
        m_criticalAlerted = m_lowAlerted = true;
        sendAlert(u"batteryCritical"_s,
                  i18nc("@title:notification", "%1 Is Almost Out of Battery", deviceName()),
                  left.isEmpty() ? i18nc("@info", "%1% left. Charge it now, or it will switch off soon.", m_level)
                                 : i18nc("@info, %2 is e.g. 'About 20 min left'", "%1% left. %2. Charge it now, or it will switch off soon.", m_level, left),
                  u"battery-caution"_s,
                  true);
    } else if (m_level <= low && !m_lowAlerted) {
        m_lowAlerted = true;
        sendAlert(u"batteryLow"_s,
                  i18nc("@title:notification", "%1 Battery Low", deviceName()),
                  left.isEmpty() ? i18nc("@info", "%1% left. Charge it soon.", m_level)
                                 : i18nc("@info, %2 is e.g. 'About 1 h 10 min left'", "%1% left. %2. Charge it soon.", m_level, left),
                  u"battery-low"_s);
    }
}

void HeadsetControlDeviceBattery::sendAlert(const QString &event, const QString &title, const QString &text, const QString &iconName, bool critical)
{
    auto notification = new KNotification(event, critical ? KNotification::Persistent : KNotification::CloseOnTimeout, this);
    notification->setAutoDelete(true);
    notification->setTitle(title);
    notification->setText(text);
    notification->setIconName(iconName);
    if (critical)
        notification->setUrgency(KNotification::CriticalUrgency);
    notification->sendEvent();
}

QString HeadsetControlDeviceBattery::deviceName() const
{
    return m_device->product().isEmpty() ? m_device->device() : m_device->product();
}

int HeadsetControlDeviceBattery::estimateMinutesLeft()
{
    const bool charging = status() == Charging;
    qint64 now = QDateTime::currentMSecsSinceEpoch();
#ifdef HEADROOM_TESTING
    now += testClockOffset();
#endif

    // Start over when charging starts or stops, or the level goes the wrong way
    if (charging != m_samplesCharging || (!m_samples.isEmpty() && (charging ? m_level < m_samples.last().second : m_level > m_samples.last().second)))
        m_samples.clear();
    m_samplesCharging = charging;
    if (m_level < 0)
        return -1;
    if (m_samples.isEmpty() || m_samples.last().second != m_level)
        m_samples.append({now, m_level});

    // The last two hours are enough, and follow changes in use
    constexpr qint64 window = 2 * 60 * 60 * 1000;
    while (m_samples.size() > 2 && now - m_samples.first().first > window)
        m_samples.removeFirst();

    if (charging && m_level >= 100)
        return 0;
    if (m_samples.size() < 2)
        return -1;

    // At least 15 minutes and 3% of change, so one jumpy reading doesn't decide it
    const qint64 spanMs = m_samples.last().first - m_samples.first().first;
    const int change = std::abs(m_samples.last().second - m_samples.first().second);
    if (spanMs < 15 * 60 * 1000 || change < 3)
        return -1;

    const double perMinute = change / (spanMs / 60000.0);
    const int remaining = charging ? 100 - m_level : m_level;
    return int(remaining / perMinute + 0.5);
}

#ifdef HEADROOM_TESTING
qint64 &HeadsetControlDeviceBattery::testClockOffset()
{
    static qint64 offset = 0;
    return offset;
}
#endif

int HeadsetControlDeviceBattery::minutesLeft() const
{
    return m_minutesLeft;
}

void HeadsetControlDeviceBattery::setMinutesLeft(int minutes)
{
    if (m_minutesLeft == minutes)
        return;
    m_minutesLeft = minutes;
    Q_EMIT minutesLeftChanged();
}

QString HeadsetControlDeviceBattery::formatMinutes(int minutes)
{
    if (minutes < 60)
        return i18nc("@info duration", "%1 min", std::max(1, minutes));
    // An estimate: to the nearest 10 minutes, or the nearest hour past 10 hours
    if (minutes >= 10 * 60)
        return i18nc("@info duration", "%1 h", (minutes + 30) / 60);
    const int rounded = (minutes + 5) / 10 * 10;
    const int hours = rounded / 60;
    const int rest = rounded % 60;
    if (rest == 0)
        return i18nc("@info duration", "%1 h", hours);
    return i18nc("@info duration", "%1 h %2 min", hours, rest);
}

QString HeadsetControlDeviceBattery::timeLeftText() const
{
    if (m_minutesLeft < 0)
        return QString();
    if (status() == Charging) {
        if (m_minutesLeft == 0)
            return i18nc("@info battery", "Fully charged");
        return i18nc("@info battery, %1 is a duration", "Full in about %1", formatMinutes(m_minutesLeft));
    }
    return i18nc("@info battery, %1 is a duration", "About %1 left", formatMinutes(m_minutesLeft));
}

QString HeadsetControlDeviceBattery::batteryIconName() const
{
    if (this->level() < 0 || !(status() == Charging || status() == Available)) {
        return u"headroom"_s;
    }

    auto level = 10 * ((this->level() + 5) / 10);
    if (status() == Charging) {
        return u"headroom-battery-%1-charging"_s.arg(level, 3, 10, '0'_L1);
    } else {
        return u"headroom-battery-%1"_s.arg(level, 3, 10, '0'_L1);
    }
}

void HeadsetControlDeviceBattery::setLevel(int newLevel)
{
    if (m_level == newLevel)
        return;

    m_level = newLevel;
    Q_EMIT levelChanged();

    // The first reading is where the steps start from, not a change
    if (m_lastNotifyLevel < 0 && m_level >= 0) {
        m_lastNotifyLevel = m_level;
        return;
    }

    auto shouldNotify = abs(m_level - m_lastNotifyLevel) >= 10;

    if (m_level <= 0 || m_level >= 100) {
        if (m_lastNotifyLevel != m_level) {
            shouldNotify = true;
        }
    }

    if (shouldNotify) {
        m_lastNotifyLevel = m_level;
        m_notifyPending = true;
    }
}

void HeadsetControlDeviceBattery::notify()
{
    auto notification = new KNotification(QStringLiteral("batteryStatus"), KNotification::CloseOnTimeout, this);
    notification->setAutoDelete(true);
    notification->setTitle(deviceName());

    if (status() == Charging) {
        if (level() == -1) {
            notification->setText(i18nc("@info:status", "Battery is charging."));
        } else {
            notification->setText(i18nc("@info:status", "Battery is charging at %1%.", level()));
        }
    } else {
        notification->setText(i18nc("@info:status", "Battery is at %1%.", level()));
    }
    if (!timeLeftText().isEmpty())
        notification->setText(notification->text() + u' ' + timeLeftText() + u'.');

    notification->setIconName(batteryIconName());
    notification->sendEvent();
}