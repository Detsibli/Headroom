#ifndef PROFILEMANAGER_H
#define PROFILEMANAGER_H

#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantList>

class HeadsetControlDevice;

/**
 * Profiles: saved headset setups to switch between in one go, like "Gaming"
 * (Game/Chat wheel, lights on) and "Calls" (Volume wheel, lights off).
 *
 * A profile holds any of: what the wheel does, the lights (on, off, color),
 * virtual surround and sidetone. Only what it holds is changed, on every
 * connected headset that has it. Profiles live in the "Profiles" group of
 * headroomrc, in the order they were made.
 */
class ProfileManager : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Profiles)
    QML_SINGLETON

    /** Maps of id, name, iconName, summary, active. */
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged FINAL)
    /** The profile the headsets are set up as right now, or empty. */
    Q_PROPERTY(QString activeId READ activeId NOTIFY profilesChanged FINAL)

public:
    explicit ProfileManager(QObject *parent = nullptr);

    static ProfileManager *create(QQmlEngine *, QJSEngine *);
    static ProfileManager *instance();

    QVariantList profiles() const;
    QString activeId() const;

    /** Saves how the primary headset is set up now. Returns the new profile's id. */
    Q_INVOKABLE QString saveCurrent(const QString &name);
    /** Saves the current setup into an existing profile. */
    Q_INVOKABLE void updateFromCurrent(const QString &id);
    /** "gaming" or "calls": a ready-made profile. */
    Q_INVOKABLE QString addPreset(const QString &preset);
    Q_INVOKABLE void rename(const QString &id, const QString &name);
    Q_INVOKABLE void remove(const QString &id);
    /** Applies a profile; "announce" shows its name on screen (from the tray or a shortcut). */
    Q_INVOKABLE void apply(const QString &id, bool announce = false);
    /** Applies the profile after the active one, or the first. */
    Q_INVOKABLE void applyNext(bool announce = true);

    /** Handles "headroom --profile <name|next>", waiting for a headset if none is found yet. */
    static void handleCommand(const QString &command);

Q_SIGNALS:
    void profilesChanged();

private:
    QStringList m_order;
    QVariantList m_list;
    QString m_activeId;
    QTimer m_refreshTimer;
    QString m_pendingCommand;

    QStringList readOrder() const;
    void writeOrder(const QStringList &order);
    QString newId() const;
    /** The current setup of the primary headset, as profile entries. */
    QVariantMap currentSetup() const;
    void writeProfile(const QString &id, const QString &name, const QString &iconName, const QVariantMap &setup);
    QVariantMap readSetup(const QString &id) const;
    bool matches(HeadsetControlDevice *device, const QVariantMap &setup) const;
    QString summary(const QVariantMap &setup) const;
    HeadsetControlDevice *primaryDevice() const;
    void watchDevices();
    void refresh();
    void runPendingCommand();
    void announce(const QString &name) const;
};

#endif // PROFILEMANAGER_H
