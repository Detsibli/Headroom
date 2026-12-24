// The headset's volume wheel, read straight from its input device: found by
// USB IDs, grabbed so the desktop stops changing the volume, one step per
// click, other keys passed on, and found again after being unplugged.
//
// This needs /dev/uinput, to make a pretend wheel, and it only runs when
// HEADROOM_TEST_UINPUT=1: the kernel shows that device to the whole desktop
// (and to any game running), so it isn't made on a desktop unasked. CI sets
// it. Events are only sent once Headroom holds the device exclusively, so none
// reach the desktop; the IDs (1234:5678) match no real headset.

#include "testenv.h"
#include "wheelinput.h"

#include <QSignalSpy>
#include <QtTest>

#include <cstring>
#include <fcntl.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

using namespace Qt::Literals::StringLiterals;

namespace
{
// A pretend headset: volume keys (the wheel) and a mute button
class FakeWheel
{
public:
    bool create()
    {
        m_fd = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        if (m_fd < 0)
            return false;
        ::ioctl(m_fd, UI_SET_EVBIT, EV_KEY);
        ::ioctl(m_fd, UI_SET_KEYBIT, KEY_VOLUMEUP);
        ::ioctl(m_fd, UI_SET_KEYBIT, KEY_VOLUMEDOWN);
        ::ioctl(m_fd, UI_SET_KEYBIT, KEY_MICMUTE);
        uinput_setup setup = {};
        setup.id.bustype = BUS_USB;
        setup.id.vendor = 0x1234;
        setup.id.product = 0x5678;
        std::strncpy(setup.name, "Headroom test wheel", UINPUT_MAX_NAME_SIZE - 1);
        if (::ioctl(m_fd, UI_DEV_SETUP, &setup) < 0 || ::ioctl(m_fd, UI_DEV_CREATE) < 0) {
            ::close(m_fd);
            m_fd = -1;
            return false;
        }
        return true;
    }

    void destroy()
    {
        if (m_fd < 0)
            return;
        ::ioctl(m_fd, UI_DEV_DESTROY);
        ::close(m_fd);
        m_fd = -1;
    }

    ~FakeWheel()
    {
        destroy();
    }

    void key(int code, int value)
    {
        send(EV_KEY, code, value);
        send(EV_SYN, SYN_REPORT, 0);
    }

private:
    int m_fd = -1;

    void send(int type, int code, int value)
    {
        input_event event = {};
        event.type = type;
        event.code = code;
        event.value = value;
        QVERIFY(::write(m_fd, &event, sizeof(event)) == sizeof(event));
    }
};

// Whether some other program could take the device now
bool grabbedBySomeoneElse(const QString &node)
{
    const int fd = ::open(QFile::encodeName(node).constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return false;
    const bool taken = ::ioctl(fd, EVIOCGRAB, 1) != 0;
    if (!taken)
        ::ioctl(fd, EVIOCGRAB, 0);
    ::close(fd);
    return taken;
}
}

class TestWheelInput : public QObject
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
        if (qEnvironmentVariable("HEADROOM_TEST_UINPUT") != "1"_L1)
            QSKIP("Set HEADROOM_TEST_UINPUT=1 to make a pretend wheel with /dev/uinput (the desktop sees it)");
        if (::access("/dev/uinput", W_OK) != 0)
            QSKIP("No access to /dev/uinput");
        // This test looks at the real input devices
        qunsetenv("HEADROOM_TEST_SYSFS_INPUT");
    }

    void init()
    {
        QVERIFY(m_wheel.create());
    }

    void cleanup()
    {
        m_wheel.destroy();
    }

    void findsAndGrabsTheWheel()
    {
        WheelInput input;
        QCOMPARE(input.state(), WheelInput::Off);
        input.setIds(u"1234"_s, u"5678"_s);
        QCOMPARE(input.state(), WheelInput::Off); // not until asked
        input.setGrabbed(true);
        QTRY_COMPARE(input.state(), WheelInput::Active);
        QVERIFY(input.nodePath().startsWith(u"/dev/input/event"_s));
        QVERIFY(grabbedBySomeoneElse(input.nodePath()));

        input.setGrabbed(false);
        QCOMPARE(input.state(), WheelInput::Off);
        QVERIFY(!grabbedBySomeoneElse(input.nodePath()));
    }

    void oneStepPerClick()
    {
        WheelInput input;
        QSignalSpy steps(&input, &WheelInput::stepped);
        input.setIds(u"1234"_s, u"5678"_s);
        input.setGrabbed(true);
        QTRY_COMPARE(input.state(), WheelInput::Active);

        m_wheel.key(KEY_VOLUMEDOWN, 1);
        m_wheel.key(KEY_VOLUMEDOWN, 0);
        m_wheel.key(KEY_VOLUMEDOWN, 1);
        m_wheel.key(KEY_VOLUMEDOWN, 0);
        QTRY_COMPARE(steps.count(), 2);
        QCOMPARE(steps.at(0).first().toInt(), -1);

        // Held down, the kernel repeats: still one step
        m_wheel.key(KEY_VOLUMEUP, 1);
        m_wheel.key(KEY_VOLUMEUP, 2);
        m_wheel.key(KEY_VOLUMEUP, 2);
        m_wheel.key(KEY_VOLUMEUP, 0);
        QTRY_COMPARE(steps.count(), 3);
        QTest::qWait(200);
        QCOMPARE(steps.count(), 3);
        QCOMPARE(steps.last().first().toInt(), 1);
    }

    void otherButtonsArentSteps()
    {
        WheelInput input;
        QSignalSpy steps(&input, &WheelInput::stepped);
        input.setIds(u"1234"_s, u"5678"_s);
        input.setGrabbed(true);
        QTRY_COMPARE(input.state(), WheelInput::Active);
        // The mute button goes on to the desktop through Headroom's own device
        m_wheel.key(KEY_MICMUTE, 1);
        m_wheel.key(KEY_MICMUTE, 0);
        QTest::qWait(200);
        QCOMPARE(steps.count(), 0);
    }

    void unpluggedAndPluggedBackIn()
    {
        WheelInput input;
        input.setIds(u"1234"_s, u"5678"_s);
        input.setGrabbed(true);
        QTRY_COMPARE(input.state(), WheelInput::Active);

        m_wheel.destroy();
        QTRY_COMPARE(input.state(), WheelInput::Searching);

        QVERIFY(m_wheel.create());
        QTRY_COMPARE(input.state(), WheelInput::Active);
    }

    void busyWhileAnotherProgramHoldsIt()
    {
        WheelInput first;
        first.setIds(u"1234"_s, u"5678"_s);
        first.setGrabbed(true);
        QTRY_COMPARE(first.state(), WheelInput::Active);

        WheelInput second;
        second.setIds(u"1234"_s, u"5678"_s);
        second.setGrabbed(true);
        QTRY_COMPARE(second.state(), WheelInput::Busy);

        first.setGrabbed(false);
        QTRY_COMPARE(second.state(), WheelInput::Active);
    }

    void otherHeadsetsAreLeftAlone()
    {
        WheelInput input;
        input.setIds(u"1234"_s, u"9999"_s);
        input.setGrabbed(true);
        QTRY_COMPARE(input.state(), WheelInput::Searching);
        QVERIFY(input.nodePath().isEmpty());
    }

private:
    FakeWheel m_wheel;
};

QTEST_GUILESS_MAIN(TestWheelInput)
#include "test_wheelinput.moc"
