#ifndef DEVICEWHEEL_H
#define DEVICEWHEEL_H

#include <QElapsedTimer>

#include <QObject>
#include <QQmlEngine>

class HeadsetControlDevice;
class WheelInput;

/**
 * What one headset's volume wheel does.
 *
 * In Volume mode the wheel is left alone and changes the system volume.
 *
 * In Game/Chat mode the headset gets two outputs, "<name> Game" and
 * "<name> Chat", both playing into it (Game through virtual surround when
 * that is on). The wheel then works like a Game/Chat dial: in the middle
 * both are at full volume, turning it up lowers Chat, turning it down
 * lowers Game.
 */
class DeviceWheel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(DeviceWheel)
    QML_UNCREATABLE("Owned by Device")

    Q_PROPERTY(Mode mode READ mode WRITE setMode NOTIFY modeChanged FINAL)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)
    Q_PROPERTY(int balance READ balance WRITE setBalance NOTIFY balanceChanged FINAL)
    Q_PROPERTY(int steps READ steps CONSTANT FINAL)
    Q_PROPERTY(int gameVolume READ gameVolume NOTIFY balanceChanged FINAL)
    Q_PROPERTY(int chatVolume READ chatVolume NOTIFY balanceChanged FINAL)
    Q_PROPERTY(bool showOsd READ showOsd WRITE setShowOsd NOTIFY showOsdChanged FINAL)
    Q_PROPERTY(bool gameSurround READ gameSurround WRITE setGameSurround NOTIFY gameSurroundChanged FINAL)
    Q_PROPERTY(QString gameName READ gameName NOTIFY namesChanged FINAL)
    Q_PROPERTY(QString chatName READ chatName NOTIFY namesChanged FINAL)
    Q_PROPERTY(InputState inputState READ inputState NOTIFY inputStateChanged FINAL)
    Q_PROPERTY(QString permissionCommand READ permissionCommand NOTIFY namesChanged FINAL)

public:
    enum Mode { Volume, GameChat };
    Q_ENUM(Mode)

    // Mirrors WheelInput::State
    enum InputState { Off, Searching, NoPermission, Busy, Active };
    Q_ENUM(InputState)

    explicit DeviceWheel(HeadsetControlDevice *device);

    Mode mode() const;
    void setMode(Mode mode);

    bool busy() const;

    /** From -steps() (all Chat) to steps() (all Game); 0 is both at full volume. */
    int balance() const;
    void setBalance(int balance);
    int steps() const;
    int gameVolume() const;
    int chatVolume() const;

    bool showOsd() const;
    void setShowOsd(bool show);

    /** Whether Game plays through this headset's virtual surround, when that is on. */
    bool gameSurround() const;
    void setGameSurround(bool gameSurround);

    QString gameName() const;
    QString chatName() const;
    InputState inputState() const;
    QString permissionCommand() const;

    QString gameSinkName() const;

    Q_INVOKABLE void toggleMode();

    /**
     * Handles "headroom --wheel-mode <volume|game-chat|toggle>" for the
     * primary headset, waiting for it to be found if needed.
     */
    static void handleCommand(const QString &command);

Q_SIGNALS:
    void modeChanged();
    void busyChanged();
    void balanceChanged();
    void showOsdChanged();
    void gameSurroundChanged();
    void namesChanged();
    void inputStateChanged();
    void errorOccurred(const QString &error);
    void infoMessage(const QString &message);

private:
    HeadsetControlDevice *m_device;
    WheelInput *m_input;
    int m_busy = 0;
    bool m_surroundWasOn = false;

    // Balance is applied by pactl, one run at a time
    bool m_applying = false;
    bool m_applyAgain = false;
    int m_gameIndex = -1;
    int m_chatIndex = -1;

    // The middle (both at full volume) holds a turn of the wheel, like a dial's click
    QElapsedTimer m_middleHold;
    int m_middleHoldDirection = 0;

    QString key() const;
    QString configPath() const;
    QString chatSinkName() const;
    QString gameOutputName() const;
    QString chatOutputName() const;
    QString buildConfig(const QString &headsetOutput, const QString &gameTarget, bool surround) const;

    void onIdsChanged();
    void onRoutingChanged();
    void onStepped(int delta);
    void runPendingCommand();

    /** Writes the Game and Chat outputs; restarts PipeWire's filter-chain only if they changed. */
    void writeOutputs(bool switching);
    void removeOutputs();
    void rememberDefaultSink();
    void applyBalance(int attempts = 1);
    void setVolumes(int attempts, bool cached);
    void showBalanceOsd();
    void setBusy(bool busy);

    QVariant readSetting(const QString &name, const QVariant &defaultValue) const;
    void writeSetting(const QString &name, const QVariant &value);
};

#endif // DEVICEWHEEL_H
