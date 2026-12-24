#include "wheelinput.h"

#include <QDir>
#include <QFile>
#include <QLoggingCategory>
#include <QSocketNotifier>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

// Every key the headset sends. Turn on with QT_LOGGING_RULES="headroom.wheel.debug=true"
Q_LOGGING_CATEGORY(HEADROOM_WHEEL, "headroom.wheel", QtWarningMsg)

using namespace Qt::Literals::StringLiterals;

namespace
{
constexpr int RetryInterval = 2000;
constexpr int BitsPerWord = sizeof(unsigned long) * 8;

QString readSysfs(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromLatin1(file.readAll()).trimmed();
}

// sysfs capability bitmaps are hex words, highest word first
bool hasBit(const QString &bitmap, int bit)
{
    const QStringList words = bitmap.split(u' ', Qt::SkipEmptyParts);
    const int index = int(words.size()) - 1 - bit / BitsPerWord;
    if (index < 0)
        return false;
    bool ok = false;
    const quint64 word = words.at(index).toULongLong(&ok, 16);
    return ok && (word >> (bit % BitsPerWord)) & 1;
}

bool testBit(const unsigned char *bits, int bit)
{
    return bits[bit / 8] & (1 << (bit % 8));
}
}

WheelInput::WheelInput(QObject *parent)
    : QObject{parent}
{
    m_retryTimer.setInterval(RetryInterval);
    connect(&m_retryTimer, &QTimer::timeout, this, &WheelInput::tryOpen);
}

WheelInput::~WheelInput()
{
    close();
}

void WheelInput::setIds(const QString &vendorId, const QString &productId)
{
    if (m_vendorId == vendorId && m_productId == productId)
        return;
    m_vendorId = vendorId;
    m_productId = productId;
    if (m_wanted) {
        close();
        tryOpen();
    }
}

void WheelInput::setGrabbed(bool grabbed)
{
    if (m_wanted == grabbed)
        return;
    m_wanted = grabbed;
    if (grabbed) {
        tryOpen();
    } else {
        m_retryTimer.stop();
        close();
        setState(Off);
    }
}

WheelInput::State WheelInput::state() const
{
    return m_state;
}

QString WheelInput::nodePath() const
{
    return m_nodePath;
}

QString WheelInput::findNode() const
{
    if (m_vendorId.isEmpty() || m_productId.isEmpty())
        return QString();

    QString inputsPath = u"/sys/class/input"_s;
#ifdef HEADROOM_TESTING
    // Tests look in a folder of their own, so they never grab a real headset's wheel
    if (qEnvironmentVariableIsSet("HEADROOM_TEST_SYSFS_INPUT"))
        inputsPath = qEnvironmentVariable("HEADROOM_TEST_SYSFS_INPUT");
#endif
    const QDir inputs(inputsPath);
    const auto entries = inputs.entryList({u"event*"_s}, QDir::Dirs | QDir::System, QDir::Name);
    for (const auto &entry : entries) {
        const QString device = inputs.filePath(entry) + u"/device"_s;
        if (readSysfs(device + u"/id/vendor"_s).compare(m_vendorId, Qt::CaseInsensitive) != 0)
            continue;
        if (readSysfs(device + u"/id/product"_s).compare(m_productId, Qt::CaseInsensitive) != 0)
            continue;
        const QString keys = readSysfs(device + u"/capabilities/key"_s);
        if (hasBit(keys, KEY_VOLUMEUP) && hasBit(keys, KEY_VOLUMEDOWN))
            return u"/dev/input/"_s + entry;
    }
    return QString();
}

void WheelInput::tryOpen()
{
    if (!m_wanted || m_fd >= 0)
        return;

    const QString node = findNode();
    if (node.isEmpty()) {
        m_nodePath.clear();
        setState(Searching);
        m_retryTimer.start();
        return;
    }
    m_nodePath = node;

    const int fd = ::open(QFile::encodeName(node).constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        setState(errno == EACCES || errno == EPERM ? NoPermission : Searching);
        m_retryTimer.start();
        return;
    }

    // Exclusive: the desktop stops seeing the wheel while this is held
    if (::ioctl(fd, EVIOCGRAB, 1) != 0) {
        ::close(fd);
        setState(Busy);
        m_retryTimer.start();
        return;
    }

    m_retryTimer.stop();
    m_fd = fd;
    m_notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &WheelInput::onReadable);
    openPassthrough();
    setState(Active);
}

void WheelInput::close()
{
    delete m_notifier;
    m_notifier = nullptr;

    if (m_fd >= 0) {
        ::ioctl(m_fd, EVIOCGRAB, 0);
        ::close(m_fd);
        m_fd = -1;
    }

    if (m_uinputFd >= 0) {
        ::ioctl(m_uinputFd, UI_DEV_DESTROY);
        ::close(m_uinputFd);
        m_uinputFd = -1;
    }
}

void WheelInput::onReadable()
{
    input_event events[64];
    for (;;) {
        const ssize_t size = ::read(m_fd, events, sizeof(events));
        if (size < 0) {
            if (errno == EAGAIN || errno == EINTR)
                return;
            // ENODEV: the headset went away. Look for it again.
            close();
            setState(Searching);
            m_retryTimer.start();
            return;
        }

        const int count = int(size / sizeof(input_event));
        for (int i = 0; i < count; ++i) {
            const input_event &event = events[i];
            if (event.type != EV_KEY)
                continue;
            qCDebug(HEADROOM_WHEEL) << "key" << event.code << "value" << event.value;
            if (event.code == KEY_VOLUMEUP || event.code == KEY_VOLUMEDOWN) {
                // 1 is a press, 0 a release, 2 a repeat the kernel adds while a key
                // stays down. Each click of the wheel is a press and a release, so
                // only presses count: repeats would run the balance to one end.
                if (event.value == 1)
                    Q_EMIT stepped(event.code == KEY_VOLUMEUP ? 1 : -1);
                continue;
            }
            passThrough(EV_KEY, event.code, event.value);
            passThrough(EV_SYN, SYN_REPORT, 0);
        }
    }
}

void WheelInput::openPassthrough()
{
    unsigned char keys[KEY_MAX / 8 + 1] = {};
    if (::ioctl(m_fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) < 0)
        return;

    QList<int> others;
    for (int code = 0; code < KEY_MAX; ++code) {
        if (testBit(keys, code) && code != KEY_VOLUMEUP && code != KEY_VOLUMEDOWN)
            others.append(code);
    }
    if (others.isEmpty())
        return;

    // Without /dev/uinput access the wheel still works; other keys are just dropped
    const int fd = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return;

    ::ioctl(fd, UI_SET_EVBIT, EV_KEY);
    for (const int code : std::as_const(others))
        ::ioctl(fd, UI_SET_KEYBIT, code);

    uinput_setup setup = {};
    setup.id.bustype = BUS_VIRTUAL;
    setup.id.vendor = m_vendorId.toUShort(nullptr, 16);
    setup.id.product = m_productId.toUShort(nullptr, 16);
    std::strncpy(setup.name, "Headroom headset buttons", UINPUT_MAX_NAME_SIZE - 1);

    if (::ioctl(fd, UI_DEV_SETUP, &setup) < 0 || ::ioctl(fd, UI_DEV_CREATE) < 0) {
        ::close(fd);
        return;
    }
    m_uinputFd = fd;
}

void WheelInput::passThrough(unsigned short type, unsigned short code, int value)
{
    if (m_uinputFd < 0)
        return;
    input_event event = {};
    event.type = type;
    event.code = code;
    event.value = value;
    if (::write(m_uinputFd, &event, sizeof(event)) < 0) {
        // Nothing useful to do; the key is lost
    }
}

void WheelInput::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    Q_EMIT stateChanged();
}
