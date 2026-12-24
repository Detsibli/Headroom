#ifndef WHEELINPUT_H
#define WHEELINPUT_H

#include <QObject>
#include <QTimer>

class QSocketNotifier;

/**
 * Reads a headset's volume wheel straight from its input device.
 *
 * Most headsets send their wheel to the computer as Volume Up and Volume
 * Down key presses. While grabbed, those presses come here instead of
 * going to the desktop, which would change the system volume. Any other
 * key on the same input (mute, media keys) is passed on unchanged through
 * a virtual keyboard, when /dev/uinput can be opened.
 *
 * The input is found by its USB vendor and product IDs, and found again
 * when the headset is unplugged or turned off and on.
 */
class WheelInput : public QObject
{
    Q_OBJECT

public:
    enum State {
        Off, ///< Not asked to grab
        Searching, ///< The headset's wheel input is not there (unplugged or off)
        NoPermission, ///< Found, but this user may not open it
        Busy, ///< Another program holds it
        Active ///< Grabbed and listening
    };
    Q_ENUM(State)

    explicit WheelInput(QObject *parent = nullptr);
    ~WheelInput() override;

    /** USB IDs as four hex digits, like "046d" and "0b1f". */
    void setIds(const QString &vendorId, const QString &productId);
    void setGrabbed(bool grabbed);

    State state() const;
    QString nodePath() const;

Q_SIGNALS:
    /** +1 for each step up (Volume Up), -1 for each step down. */
    void stepped(int delta);
    void stateChanged();

private:
    QString m_vendorId;
    QString m_productId;
    bool m_wanted = false;
    State m_state = Off;
    QString m_nodePath;

    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
    int m_uinputFd = -1;
    QTimer m_retryTimer;

    void tryOpen();
    void close();
    void onReadable();
    void setState(State state);
    QString findNode() const;
    void openPassthrough();
    void passThrough(unsigned short type, unsigned short code, int value);
};

#endif // WHEELINPUT_H
