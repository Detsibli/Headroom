// The tray icon: colored or monochrome, as Preferences says, switched while running.

#include "headsetcontrol.h"
#include "headsetkontrolapplication.h"
#include "headsetkontrolconfig.h"
#include "headsetkontrolnotifieritem.h"
#include "testenv.h"

#include <KLocalizedContext>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QtTest>

using namespace Qt::Literals::StringLiterals;

// Plasma's side of the tray, for the test's private bus: with a host registered,
// the tray icon goes over D-Bus as it does on a desktop
class FakeWatcher : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierWatcher")
    Q_PROPERTY(bool IsStatusNotifierHostRegistered READ hostRegistered)
    Q_PROPERTY(int ProtocolVersion READ protocolVersion)
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems READ items)

public:
    bool hostRegistered() const { return true; }
    int protocolVersion() const { return 0; }
    QStringList items() const { return m_items; }
    QString item;

public Q_SLOTS:
    void RegisterStatusNotifierItem(const QString &service, const QDBusMessage &message)
    {
        // A service name, or just the path on the caller's own connection
        item = service.startsWith(u'/') ? message.service() : service;
        m_items << item;
        Q_EMIT StatusNotifierItemRegistered(item);
    }
    void RegisterStatusNotifierHost(const QString &) { }

Q_SIGNALS:
    void StatusNotifierItemRegistered(const QString &service);
    void StatusNotifierItemUnregistered(const QString &service);
    void StatusNotifierHostRegistered();

private:
    QStringList m_items;
};

class TestTray : public QObject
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
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerObject(u"/StatusNotifierWatcher"_s, &m_watcher, QDBusConnection::ExportAllContents));
        QVERIFY(bus.registerService(u"org.kde.StatusNotifierWatcher"_s));
        // KDE's "icons changed", which has the panel look up icons again
        QVERIFY(bus.connect(QString(), u"/KIconLoader"_s, u"org.kde.KIconLoader"_s, u"iconChanged"_s, this, SLOT(onIconsChanged())));
        auto config = HeadsetKontrolConfig::instance();
        config->setTrayIconStyle(u"colored"_s);
        config->setRunInBackground(false);
        m_app = new HeadsetKontrolApplication(this);
        config->setRunInBackground(true);
        QTRY_VERIFY(tray());
        QTRY_VERIFY(!m_watcher.item.isEmpty());
        QTest::qWait(200);
        m_iconsChangedAtStart = m_iconsChanged;
    }

    void startsColored()
    {
        m_colored = snapshot();
        QVERIFY(!m_colored.endsWith(u"-symbolic"_s));
        QVERIFY(!m_colored.isEmpty());
    }

    void switchesToMonochrome()
    {
        HeadsetKontrolConfig::instance()->setTrayIconStyle(u"monochrome"_s);
        QTRY_VERIFY(snapshot() != m_colored);
        const QString monochrome = snapshot();
        QVERIFY2(monochrome.startsWith(u"picture:"_s) || monochrome.endsWith(u"-symbolic"_s), qPrintable(monochrome));
        // A panel that looked for these icons before they were installed keeps
        // what it found then, the colored icon for both: picking a style has it look again
        if (!monochrome.startsWith(u"picture:"_s))
            QTRY_COMPARE(m_iconsChanged, m_iconsChangedAtStart + 1);
    }

    void andBack()
    {
        HeadsetKontrolConfig::instance()->setTrayIconStyle(u"colored"_s);
        QTRY_COMPARE(snapshot(), m_colored);
    }

    void manyTimesQuickly()
    {
        // Clicking back and forth: it ends on the last choice, and doesn't hang
        QElapsedTimer timer;
        timer.start();
        for (int i = 0; i < 20; ++i)
            HeadsetKontrolConfig::instance()->setTrayIconStyle(i % 2 ? u"colored"_s : u"monochrome"_s);
        QVERIFY2(timer.elapsed() < 2000, qPrintable(u"took %1 ms"_s.arg(timer.elapsed())));
        QTRY_COMPARE(snapshot(), m_colored);
        // Once a run is enough: not every program reloading its icons at each click
        QVERIFY(m_iconsChanged <= m_iconsChangedAtStart + 1);
    }

    void tellsThePanel()
    {
        // Plasma looks again only when the tray item says its icon changed
        QVERIFY(QDBusConnection::sessionBus().connect(m_watcher.item, u"/StatusNotifierItem"_s, u"org.kde.StatusNotifierItem"_s, u"NewIcon"_s, this, SLOT(onNewIcon())));
        for (const auto &style : {u"monochrome"_s, u"colored"_s, u"monochrome"_s, u"colored"_s}) {
            const int before = m_newIcons;
            HeadsetKontrolConfig::instance()->setTrayIconStyle(style);
            QTRY_VERIFY2(m_newIcons > before, qPrintable(style));
        }
        QDBusConnection::sessionBus().disconnect(m_watcher.item, u"/StatusNotifierItem"_s, u"org.kde.StatusNotifierItem"_s, u"NewIcon"_s, this, SLOT(onNewIcon()));
    }

    // Preferences, clicked with the mouse as you would
    void preferencesButtons()
    {
        HeadsetKontrolConfig::instance()->setTrayIconStyle(u"colored"_s);
        qmlRegisterSingletonInstance("io.github.headroom", 1, 0, "Config", HeadsetKontrolConfig::instance());
        qmlRegisterSingletonInstance("io.github.headroom", 1, 0, "HeadsetControl", HeadsetControl::instance());
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextObject(new KLocalizedContext(&engine));
        engine.addImportPath(QStringLiteral(HEADROOM_TEST_QML_DIR));
        engine.loadData(R"(
            import QtQuick
            import QtQuick.Controls
            import io.github.headroom
            ApplicationWindow {
                width: 640; height: 900; visible: true
                PreferencesDialog { id: prefs; app: null; settingsView: null }
                Component.onCompleted: prefs.open()
            }
        )");
        QCOMPARE(engine.rootObjects().size(), 1);
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(QTest::qWaitForWindowExposed(window));

        // A toggle group's button, by its label. The dialog sits in the window's
        // overlay, so this walks the items as drawn, from the very top.
        auto button = [window](const QString &label) -> QQuickItem * {
            QQuickItem *top = window->contentItem();
            while (top->parentItem())
                top = top->parentItem();
            QList<QQuickItem *> items{top};
            while (!items.isEmpty()) {
                QQuickItem *item = items.takeFirst();
                items += item->childItems();
                const QVariant data = item->property("modelData");
                const QString text = data.canConvert<QJSValue>() ? data.value<QJSValue>().property(u"label"_s).toString()
                                                                 : data.toMap().value(u"label"_s).toString();
                if (text == label && item->isVisible() && item->property("selected").isValid())
                    return item;
            }
            return nullptr;
        };
        auto click = [window](QQuickItem *item) {
            QTest::mouseClick(window, Qt::LeftButton, {}, item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
        };

        QTRY_VERIFY(button(u"Monochrome"_s));
        QTest::qWait(400); // the dialog fades in
        for (int round = 0; round < 3; ++round) {
            click(button(u"Monochrome"_s));
            QTRY_COMPARE(HeadsetKontrolConfig::instance()->trayIconStyle(), u"monochrome"_s);
            QTRY_VERIFY(button(u"Monochrome"_s)->property("selected").toBool());
            QTRY_VERIFY(snapshot() != m_colored);

            click(button(u"Colored"_s));
            QTRY_COMPARE(HeadsetKontrolConfig::instance()->trayIconStyle(), u"colored"_s);
            QTRY_VERIFY(button(u"Colored"_s)->property("selected").toBool());
            QTRY_COMPARE(snapshot(), m_colored);
        }
    }

public Q_SLOTS:
    // Not a test: QtTest runs only private slots
    void onNewIcon()
    {
        ++m_newIcons;
    }
    void onIconsChanged()
    {
        ++m_iconsChanged;
    }

private:
    int m_newIcons = 0;
    int m_iconsChanged = 0;
    int m_iconsChangedAtStart = 0;

    KStatusNotifierItem *tray() const
    {
        return m_app->findChild<KStatusNotifierItem *>();
    }

    QVariant trayProperty(const QString &name) const
    {
        auto call = QDBusMessage::createMethodCall(m_watcher.item, u"/StatusNotifierItem"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
        call << u"org.kde.StatusNotifierItem"_s << name;
        // The tray item is in this process: wait with the event loop running, so it can answer
        QDBusPendingCallWatcher watcher(QDBusConnection::sessionBus().asyncCall(call, 5000));
        QEventLoop loop;
        connect(&watcher, &QDBusPendingCallWatcher::finished, &loop, &QEventLoop::quit);
        if (!watcher.isFinished())
            loop.exec();
        return watcher.reply().arguments().value(0).value<QDBusVariant>().variant();
    }

    // What Plasma is sent: a picture (which it uses first, when there is one) or an icon name
    QString snapshot() const
    {
        const QDBusArgument pixmaps = trayProperty(u"IconPixmap"_s).value<QDBusArgument>();
        QByteArray pictures;
        pixmaps.beginArray();
        while (!pixmaps.atEnd()) {
            int width, height;
            QByteArray data;
            pixmaps.beginStructure();
            pixmaps >> width >> height >> data;
            pixmaps.endStructure();
            pictures += data;
        }
        pixmaps.endArray();
        if (!pictures.isEmpty())
            return u"picture:"_s + QString::number(qHash(pictures));
        const QString name = trayProperty(u"IconName"_s).toString();
        return name.isEmpty() ? QString() : u"name:"_s + name;
    }

    FakeWatcher m_watcher;
    HeadsetKontrolApplication *m_app = nullptr;
    QString m_colored;
};

QTEST_MAIN(TestTray)
#include "test_tray.moc"
