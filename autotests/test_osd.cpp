// The on-screen display: Plasma's own (over D-Bus) for a normal install, and
// Headroom's own window in a Flatpak, which may not talk to plasmashell.

#include "headsetkontrolconfig.h"
#include "osd.h"
#include "testenv.h"

#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtTest>

using namespace Qt::Literals::StringLiterals;

class TestOsd : public QObject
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
        m_plasma.reset(makePlasmaOsd());
        QVERIFY(m_plasma->isRegistered());
        // The QML files from the build, and the C++ the app registers with them
        qmlRegisterSingletonInstance("io.github.headroom", 1, 0, "Config", HeadsetKontrolConfig::instance());
        m_engine.addImportPath(QStringLiteral(HEADROOM_TEST_QML_DIR));
        Osd::instance()->setEngine(&m_engine);
    }

    void init()
    {
        m_plasma->clear();
        m_plasma->setReply(nullptr);
        qunsetenv("HEADROOM_TEST_FLATPAK");
    }

    void barGoesToPlasma()
    {
        Osd::show(u"audio-headset"_s, u"Game 70% · Chat 100%"_s, 35);
        QTRY_COMPARE(m_plasma->calls().size(), 1);
        const auto call = m_plasma->calls().first();
        QCOMPARE(call.member(), u"mediaPlayerVolumeChanged"_s);
        QCOMPARE(call.interface(), u"org.kde.osdService"_s);
        QCOMPARE(call.arguments(), (QVariantList{35, u"Game 70% · Chat 100%"_s, u"audio-headset"_s}));
    }

    void textGoesToPlasma()
    {
        Osd::show(u"bookmarks"_s, u"Profile: Gaming"_s);
        QTRY_COMPARE(m_plasma->calls().size(), 1);
        QCOMPARE(m_plasma->calls().first().member(), u"showText"_s);
        QCOMPARE(m_plasma->calls().first().arguments(), (QVariantList{u"bookmarks"_s, u"Profile: Gaming"_s}));
    }

    void plasmaWithoutTheBarGetsText()
    {
        m_plasma->setReply([](const QDBusMessage &call) {
            if (call.member() == "mediaPlayerVolumeChanged"_L1)
                return call.createErrorReply(QDBusError::UnknownMethod, u"No such method"_s);
            return call.createReply();
        });
        Osd::show(u"audio-headset"_s, u"Game 100% · Chat 50%"_s, 75);
        QTRY_COMPARE(m_plasma->calls(u"showText"_s).size(), 1);
        QCOMPARE(m_plasma->calls(u"showText"_s).first().arguments(), (QVariantList{u"audio-headset"_s, u"Game 100% · Chat 50%"_s}));
    }

    void flatpakShowsItsOwnWindow()
    {
        qputenv("HEADROOM_TEST_FLATPAK", "1");
        Osd::show(u"audio-headset"_s, u"Game 40% · Chat 100%"_s, 20);
        QTest::qWait(200);
        QVERIFY(m_plasma->calls().isEmpty());

        QQuickWindow *window = nullptr;
        for (auto w : QGuiApplication::topLevelWindows()) {
            if (auto quick = qobject_cast<QQuickWindow *>(w); quick && quick->isVisible())
                window = quick;
        }
        QVERIFY(window);
        QVERIFY(window->flags().testFlag(Qt::WindowDoesNotAcceptFocus));
        QVERIFY(window->flags().testFlag(Qt::WindowStaysOnTopHint));
        // What it shows
        QCOMPARE(window->property("text").toString(), u"Game 40% · Chat 100%"_s);
        QCOMPARE(window->property("iconName").toString(), u"audio-headset"_s);
        QCOMPARE(window->property("percent").toInt(), 20);
        // Near the bottom of the screen, in the middle
        const QRect area = window->screen()->availableGeometry();
        QCOMPARE(window->x() + window->width() / 2, area.center().x());
        QVERIFY(window->y() > area.center().y());

        // And it goes away by itself
        QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 5000);
    }

private:
    std::unique_ptr<DBusService> m_plasma;
    QQmlApplicationEngine m_engine;
};

QTEST_MAIN(TestOsd)
#include "test_osd.moc"
