#ifndef CHATROUTER_H
#define CHATROUTER_H

#include <QObject>
#include <QProcess>
#include <QQmlEngine>
#include <QSet>
#include <QTimer>
#include <QVariantList>

/**
 * Sends voice chat apps to a headset's Chat output on their own.
 *
 * Watches PipeWire (through "pactl subscribe") for new audio streams. A stream
 * from an app on the chat list that plays to a headset's Game output is moved
 * to the same headset's Chat output. Each stream is moved once, when it shows
 * up: one the user moves back stays where they put it, and streams playing
 * anywhere else (speakers, say) are left alone.
 *
 * Works from the outputs alone, so it follows every headset in Game/Chat mode.
 */
class ChatRouter : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    /** Apps playing sound right now: maps of name, key, iconName, chat (on the list), inChat (playing to Chat). */
    Q_PROPERTY(QVariantList streams READ streams NOTIFY streamsChanged FINAL)

public:
    explicit ChatRouter(QObject *parent = nullptr);
    ~ChatRouter() override;

    static ChatRouter *create(QQmlEngine *, QJSEngine *);
    static ChatRouter *instance();

    QVariantList streams() const;

    /** Puts an app on the chat list or takes it off, and moves what it's playing now. */
    Q_INVOKABLE void setAppIsChat(const QString &key, bool chat);
    /** Adds a name typed by the user to the chat list. */
    Q_INVOKABLE void addApp(const QString &name);
    Q_INVOKABLE void removeApp(const QString &name);
    Q_INVOKABLE void resetApps();
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void streamsChanged();

private:
    struct Stream {
        int index = -1;
        QString name;
        QString key;
        QString iconName;
        QString sink;
        QStringList matchText;
    };

    QProcess m_subscribe;
    QTimer m_refreshTimer;
    QTimer m_restartTimer;

    QList<Stream> m_streams;
    QVariantList m_streamList;
    // Streams already looked at, so each is moved at most once
    QSet<int> m_seen;
    QSet<QString> m_chatSinks;
    bool m_refreshing = false;
    bool m_refreshAgain = false;

    // Moves Headroom asked for, by stream, until a listing shows how they went.
    // A listing taken while one was under way still says where it was before.
    struct Move {
        QString sink; // where it should end up
        QString running; // the move under way, if any: one at a time, in order
        quint64 doneAt = 0; // when the last one ended, on m_clock
    };
    QHash<int, Move> m_moves;
    quint64 m_clock = 0;

    void startWatching();
    void onSubscribeOutput();
    void onListed(const QByteArray &sinksJson, const QByteArray &inputsJson, quint64 listedAt);
    /** Moves the app's streams between its headset's Game and Chat outputs. */
    void moveApp(const QString &key, bool toChat);
    void move(int index, const QString &sink);
    void startMove(int index, const QString &sink);

    bool isChatApp(const Stream &stream) const;
    static QString chatSinkFor(const QString &gameSink);
    static QString gameSinkFor(const QString &chatSink);
};

#endif // CHATROUTER_H
