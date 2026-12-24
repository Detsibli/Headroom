// Battery: status, time left (the headset's own figure or Headroom's estimate),
// tray icon names, and the low, almost-empty, charged and every-10% notifications.

#include "headsetcontrol.h"
#include "headsetcontroldevice.h"
#include "headsetcontroldevicebattery.h"
#include "headsetkontrolconfig.h"
#include "testenv.h"

#include <QDBusArgument>
#include <QtTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
constexpr qint64 Minute = 60 * 1000;

QVariantHash reading(int level, const QString &status = u"BATTERY_AVAILABLE"_s, int reportedMinutes = -1)
{
    QVariantHash hash{{u"level"_s, level}, {u"status"_s, status}};
    if (reportedMinutes >= 0)
        hash.insert(status == "BATTERY_CHARGING"_L1 ? u"time_to_full_min"_s : u"time_to_empty_min"_s, reportedMinutes);
    return hash;
}

QString summaryOf(const QDBusMessage &notify)
{
    return notify.arguments().at(3).toString();
}

QString bodyOf(const QDBusMessage &notify)
{
    return notify.arguments().at(4).toString();
}
}

class TestBattery : public QObject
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
        m_notifications.reset(makeNotificationServer());
        QVERIFY(m_notifications->isRegistered());
    }

    void init()
    {
        TestEnv::resetHome();
        HeadsetControlDeviceBattery::testClockOffset() = 0;
        // A fresh headset each time, so no alert or sample carries over
        m_device = new HeadsetControlDevice(HeadsetControl::instance());
        QVariantHash hash = FakeHeadset::g733().toVariantHash();
        hash.remove(u"battery"_s);
        hash[u"capabilities"_s] = QStringList{u"CAP_BATTERY_STATUS"_s};
        m_device->update(hash);
        m_battery = m_device->battery();
        m_notifications->clear();
    }

    void cleanup()
    {
        delete m_device;
    }

    // Status ------------------------------------------------------------

    void status_data()
    {
        QTest::addColumn<QString>("reported");
        QTest::addColumn<HeadsetControlDeviceBattery::Status>("status");
        QTest::newRow("available") << u"BATTERY_AVAILABLE"_s << HeadsetControlDeviceBattery::Available;
        QTest::newRow("charging") << u"BATTERY_CHARGING"_s << HeadsetControlDeviceBattery::Charging;
        QTest::newRow("hid error") << u"BATTERY_HIDERROR"_s << HeadsetControlDeviceBattery::HidError;
        QTest::newRow("timeout") << u"BATTERY_TIMEOUT"_s << HeadsetControlDeviceBattery::Timeout;
        QTest::newRow("headset off") << u"BATTERY_UNAVAILABLE"_s << HeadsetControlDeviceBattery::Unavailable;
        QTest::newRow("anything else") << u"WHATEVER"_s << HeadsetControlDeviceBattery::Unavailable;
    }

    void status()
    {
        QFETCH(QString, reported);
        QFETCH(HeadsetControlDeviceBattery::Status, status);
        m_battery->update(reading(50, reported));
        QCOMPARE(m_battery->status(), status);
        QCOMPARE(m_battery->level(), 50);
    }

    void asleepWhenTheBatteryCannotBeRead()
    {
        m_battery->update(reading(-1, u"BATTERY_UNAVAILABLE"_s));
        QVERIFY(m_device->isAsleep());
        m_battery->update(reading(60));
        QVERIFY(!m_device->isAsleep());
    }

    // Time left ---------------------------------------------------------

    void formatMinutes_data()
    {
        QTest::addColumn<int>("minutes");
        QTest::addColumn<QString>("text");
        QTest::newRow("under a minute") << 0 << u"1 min"_s;
        QTest::newRow("minutes") << 45 << u"45 min"_s;
        QTest::newRow("one hour") << 60 << u"1 h"_s;
        QTest::newRow("rounds down to the hour") << 64 << u"1 h"_s;
        QTest::newRow("to the nearest 10 min") << 65 << u"1 h 10 min"_s;
        QTest::newRow("hours and minutes") << 125 << u"2 h 10 min"_s;
        QTest::newRow("rounds up to 10 h") << 596 << u"10 h"_s;
        QTest::newRow("past 10 h, whole hours") << 659 << u"11 h"_s;
    }

    void formatMinutes()
    {
        QFETCH(int, minutes);
        QFETCH(QString, text);
        QCOMPARE(HeadsetControlDeviceBattery::formatMinutes(minutes), text);
    }

    void usesTheHeadsetsOwnEstimate()
    {
        m_battery->update(reading(80, u"BATTERY_AVAILABLE"_s, 720));
        QCOMPARE(m_battery->minutesLeft(), 720);
        QCOMPARE(m_battery->timeLeftText(), u"About 12 h left"_s);
    }

    void usesTheHeadsetsOwnChargingEstimate()
    {
        m_battery->update(reading(50, u"BATTERY_CHARGING"_s, 80));
        QCOMPARE(m_battery->timeLeftText(), u"Full in about 1 h 20 min"_s);
    }

    void fullWhenChargedToTheTop()
    {
        m_battery->update(reading(100, u"BATTERY_CHARGING"_s));
        QCOMPARE(m_battery->minutesLeft(), 0);
        QCOMPARE(m_battery->timeLeftText(), u"Fully charged"_s);
    }

    void noEstimateFromTooLittle()
    {
        m_battery->update(reading(80));
        QCOMPARE(m_battery->minutesLeft(), -1);
        QVERIFY(m_battery->timeLeftText().isEmpty());

        // 10 minutes and 1% is not enough to go on
        HeadsetControlDeviceBattery::testClockOffset() += 10 * Minute;
        m_battery->update(reading(79));
        QCOMPARE(m_battery->minutesLeft(), -1);
    }

    void estimatesFromHowFastItDrains()
    {
        m_battery->update(reading(80));
        HeadsetControlDeviceBattery::testClockOffset() += 10 * Minute;
        m_battery->update(reading(79));
        HeadsetControlDeviceBattery::testClockOffset() += 10 * Minute;
        m_battery->update(reading(77));
        // 3% in 20 minutes: 77% lasts about 513 minutes
        QCOMPARE(m_battery->minutesLeft(), 513);
        QCOMPARE(m_battery->timeLeftText(), u"About 8 h 30 min left"_s);
    }

    void estimatesTimeToFull()
    {
        m_battery->update(reading(50, u"BATTERY_CHARGING"_s));
        HeadsetControlDeviceBattery::testClockOffset() += 30 * Minute;
        m_battery->update(reading(60, u"BATTERY_CHARGING"_s));
        // 10% in 30 minutes: 40% more takes 2 hours
        QCOMPARE(m_battery->minutesLeft(), 120);
        QCOMPARE(m_battery->timeLeftText(), u"Full in about 2 h"_s);
    }

    void startsOverWhenChargingStarts()
    {
        m_battery->update(reading(80));
        HeadsetControlDeviceBattery::testClockOffset() += 30 * Minute;
        m_battery->update(reading(70));
        QVERIFY(m_battery->minutesLeft() > 0);
        m_battery->update(reading(71, u"BATTERY_CHARGING"_s));
        QCOMPARE(m_battery->minutesLeft(), -1);
    }

    void noTimeLeftWhileOff()
    {
        m_battery->update(reading(80, u"BATTERY_AVAILABLE"_s, 600));
        m_battery->update(reading(-1, u"BATTERY_UNAVAILABLE"_s));
        QCOMPARE(m_battery->minutesLeft(), -1);
        QVERIFY(m_battery->timeLeftText().isEmpty());
    }

    // Tray icons --------------------------------------------------------

    void iconName_data()
    {
        QTest::addColumn<int>("level");
        QTest::addColumn<QString>("status");
        QTest::addColumn<QString>("icon");
        QTest::newRow("rounded to 10") << 47 << u"BATTERY_AVAILABLE"_s << u"headroom-battery-050"_s;
        QTest::newRow("empty") << 0 << u"BATTERY_AVAILABLE"_s << u"headroom-battery-000"_s;
        QTest::newRow("full") << 100 << u"BATTERY_AVAILABLE"_s << u"headroom-battery-100"_s;
        QTest::newRow("charging") << 64 << u"BATTERY_CHARGING"_s << u"headroom-battery-060-charging"_s;
        QTest::newRow("off") << -1 << u"BATTERY_UNAVAILABLE"_s << u"headroom"_s;
        QTest::newRow("error") << 50 << u"BATTERY_HIDERROR"_s << u"headroom"_s;
    }

    void iconName()
    {
        QFETCH(int, level);
        QFETCH(QString, status);
        QFETCH(QString, icon);
        m_battery->update(reading(level, status));
        QCOMPARE(m_battery->batteryIconName(), icon);
    }

    void everyTrayIconExists()
    {
        for (int level = 0; level <= 100; level += 10) {
            for (const QString &suffix : {QString(), u"-charging"_s}) {
                for (const QString &style : {QString(), u"-symbolic"_s}) {
                    const QString name = u"headroom-battery-%1%2%3.svg"_s.arg(level, 3, 10, u'0').arg(suffix, style);
                    QVERIFY2(QFile::exists(QStringLiteral(HEADROOM_SOURCE_DIR) + u"/icons/sc-status-"_s + name), qPrintable(name));
                }
            }
        }
    }

    // Alerts -------------------------------------------------------------

    void lowBatteryAlertOnce()
    {
        m_battery->update(reading(30));
        m_battery->update(reading(20));
        QTRY_COMPARE(m_notifications->calls(u"Notify"_s).size(), 1);
        const auto notify = m_notifications->calls(u"Notify"_s).first();
        QCOMPARE(summaryOf(notify), u"G733 Gaming Headset Battery Low"_s);
        QVERIFY(bodyOf(notify).startsWith(u"20% left."_s));

        // Lower still, but not "almost out": no second alert
        m_battery->update(reading(15));
        QTest::qWait(300);
        QCOMPARE(m_notifications->calls(u"Notify"_s).size(), 1);
    }

    void lowAlertSaysTheTimeLeft()
    {
        m_battery->update(reading(20, u"BATTERY_AVAILABLE"_s, 70));
        QTRY_COMPARE(m_notifications->calls(u"Notify"_s).size(), 1);
        QCOMPARE(bodyOf(m_notifications->calls(u"Notify"_s).first()), u"20% left. About 1 h 10 min left. Charge it soon."_s);
    }

    void almostOutAlertIsCritical()
    {
        m_battery->update(reading(5));
        QTRY_COMPARE(m_notifications->calls(u"Notify"_s).size(), 1);
        const auto notify = m_notifications->calls(u"Notify"_s).first();
        QCOMPARE(summaryOf(notify), u"G733 Gaming Headset Is Almost Out of Battery"_s);
        const auto hints = qdbus_cast<QVariantMap>(notify.arguments().at(6).value<QDBusArgument>());
        QCOMPARE(hints.value(u"urgency"_s).toInt(), 2);
    }

    void alertsAgainAfterCharging()
    {
        m_battery->update(reading(19));
        QTRY_COMPARE(m_notifications->calls(u"Notify"_s).size(), 1);
        m_battery->update(reading(30, u"BATTERY_CHARGING"_s));
        m_battery->update(reading(30));
        m_battery->update(reading(19));
        QTRY_COMPARE(m_notifications->calls(u"Notify"_s).size(), 2);
    }

    void lowLevelCanBeChanged()
    {
        HeadsetKontrolConfig::instance()->setLowBatteryLevel(35);
        m_battery->update(reading(36));
        QTest::qWait(200);
        QCOMPARE(m_notifications->calls(u"Notify"_s).size(), 0);
        m_battery->update(reading(35));
        QTRY_COMPARE(m_notifications->calls(u"Notify"_s).size(), 1);
    }

    void lowAlertsCanBeTurnedOff()
    {
        HeadsetKontrolConfig::instance()->setLowBatteryAlert(false);
        m_battery->update(reading(19));
        m_battery->update(reading(3));
        QTest::qWait(300);
        QCOMPARE(m_notifications->calls(u"Notify"_s).size(), 0);
    }

    void chargedAlert()
    {
        m_battery->update(reading(98, u"BATTERY_CHARGING"_s));
        m_battery->update(reading(100, u"BATTERY_CHARGING"_s));
        QTRY_COMPARE(m_notifications->calls(u"Notify"_s).size(), 1);
        QCOMPARE(summaryOf(m_notifications->calls(u"Notify"_s).first()), u"G733 Gaming Headset Is Charged"_s);

        // Not again while it stays full
        m_battery->update(reading(100, u"BATTERY_CHARGING"_s));
        QTest::qWait(200);
        QCOMPARE(m_notifications->calls(u"Notify"_s).size(), 1);
    }

    void noChargedAlertWhenAlreadyFullAtStart()
    {
        m_battery->update(reading(100, u"BATTERY_CHARGING"_s));
        QTest::qWait(300);
        QCOMPARE(m_notifications->calls(u"Notify"_s).size(), 0);
    }

    void chargedAlertCanBeTurnedOff()
    {
        HeadsetKontrolConfig::instance()->setFullChargeAlert(false);
        m_battery->update(reading(98, u"BATTERY_CHARGING"_s));
        m_battery->update(reading(100, u"BATTERY_CHARGING"_s));
        QTest::qWait(300);
        QCOMPARE(m_notifications->calls(u"Notify"_s).size(), 0);
    }

    void regularUpdatesEveryTenPercent()
    {
        HeadsetKontrolConfig::instance()->setRegularBatteryUpdates(true);
        m_battery->update(reading(90));
        m_battery->update(reading(85));
        QTest::qWait(200);
        QCOMPARE(m_notifications->calls(u"Notify"_s).size(), 0);
        m_battery->update(reading(80));
        QTRY_COMPARE(m_notifications->calls(u"Notify"_s).size(), 1);
        QCOMPARE(bodyOf(m_notifications->calls(u"Notify"_s).first()), u"Battery is at 80%."_s);
    }

    void noRegularUpdatesByDefault()
    {
        m_battery->update(reading(90));
        m_battery->update(reading(70));
        QTest::qWait(300);
        QCOMPARE(m_notifications->calls(u"Notify"_s).size(), 0);
    }

private:
    std::unique_ptr<DBusService> m_notifications;
    HeadsetControlDevice *m_device = nullptr;
    HeadsetControlDeviceBattery *m_battery = nullptr;
};

QTEST_MAIN(TestBattery)
#include "test_battery.moc"
