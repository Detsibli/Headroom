#include "chatrouter.h"

#include <QCoreApplication>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <qapplicationstatic.h>

#include "headsetkontrolconfig.h"

using namespace Qt::Literals::StringLiterals;

Q_LOGGING_CATEGORY(HEADROOM_CHAT, "headroom.chat", QtWarningMsg)

Q_APPLICATION_STATIC(ChatRouter, s_chatRouter, QCoreApplication::instance())

namespace
{
// Game and Chat outputs keep the old prefix, so apps remember the outputs they were set to
const auto GamePrefix = u"headsetkontrol-game-"_s;
const auto ChatPrefix = u"headsetkontrol-chat-"_s;
}

ChatRouter::ChatRouter(QObject *parent)
    : QObject(parent)
{
    QQmlEngine::setObjectOwnership(this, QQmlEngine::CppOwnership);

    // Events come in bursts (a new stream brings several): look once they settle
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(150);
    connect(&m_refreshTimer, &QTimer::timeout, this, &ChatRouter::refresh);

    // pactl stops when PipeWire restarts: watch again after a moment
    m_restartTimer.setSingleShot(true);
    m_restartTimer.setInterval(2000);
    connect(&m_restartTimer, &QTimer::timeout, this, &ChatRouter::startWatching);

    connect(&m_subscribe, &QProcess::readyReadStandardOutput, this, &ChatRouter::onSubscribeOutput);
    connect(&m_subscribe, &QProcess::finished, this, [this]() {
        m_restartTimer.start();
    });
    connect(&m_subscribe, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            qCWarning(HEADROOM_CHAT) << "pactl could not be started; chat apps won't move to Chat on their own";
    });

    auto config = HeadsetKontrolConfig::instance();
    connect(config, &HeadsetKontrolConfig::AutoRouteChatChanged, this, [this]() {
        // Turned on: give what's playing now a look too
        m_seen.clear();
        refresh();
    });
    connect(config, &HeadsetKontrolConfig::ChatAppsChanged, this, &ChatRouter::refresh);

    QTimer::singleShot(0, this, &ChatRouter::startWatching);
}

ChatRouter::~ChatRouter()
{
    // pactl ends as m_subscribe goes, after the timers: nothing may answer it then
    m_subscribe.disconnect(this);
    m_subscribe.kill();
    m_subscribe.waitForFinished(1000);
}

ChatRouter *ChatRouter::create(QQmlEngine *, QJSEngine *)
{
    return instance();
}

ChatRouter *ChatRouter::instance()
{
    return s_chatRouter;
}

QVariantList ChatRouter::streams() const
{
    return m_streamList;
}

void ChatRouter::startWatching()
{
    if (m_subscribe.state() != QProcess::NotRunning)
        return;
    m_subscribe.start(u"pactl"_s, {u"subscribe"_s});
    refresh();
}

void ChatRouter::onSubscribeOutput()
{
    bool relevant = false;
    while (m_subscribe.canReadLine()) {
        // "Event 'new' on sink-input #123", "Event 'remove' on sink #45", ...
        const QByteArray line = m_subscribe.readLine();
        if (line.contains(" on sink") && !line.contains("'change'"))
            relevant = true;
    }
    if (relevant)
        m_refreshTimer.start();
}

void ChatRouter::refresh()
{
    if (m_refreshing) {
        m_refreshAgain = true;
        return;
    }
    m_refreshing = true;

    auto sinks = new QProcess(this);
    connect(sinks, &QProcess::finished, this, [this, sinks]() {
        sinks->deleteLater();
        const QByteArray sinksJson = sinks->readAllStandardOutput();

        auto inputs = new QProcess(this);
        const quint64 listedAt = ++m_clock;
        connect(inputs, &QProcess::finished, this, [this, inputs, sinksJson, listedAt]() {
            inputs->deleteLater();
            onListed(sinksJson, inputs->readAllStandardOutput(), listedAt);
            m_refreshing = false;
            if (std::exchange(m_refreshAgain, false))
                refresh();
        });
        inputs->start(u"pactl"_s, {u"-f"_s, u"json"_s, u"list"_s, u"sink-inputs"_s});
    });
    sinks->start(u"pactl"_s, {u"-f"_s, u"json"_s, u"list"_s, u"sinks"_s});
}

void ChatRouter::onListed(const QByteArray &sinksJson, const QByteArray &inputsJson, quint64 listedAt)
{
    QHash<int, QString> sinkNames;
    QSet<QString> chatSinks;
    for (const auto &value : QJsonDocument::fromJson(sinksJson).array()) {
        const auto sink = value.toObject();
        const QString name = sink.value(u"name"_s).toString();
        sinkNames.insert(sink.value(u"index"_s).toInt(-1), name);
        if (name.startsWith(ChatPrefix))
            chatSinks.insert(name);
    }

    // A headset's Chat output just showed up (Game/Chat turned on, PipeWire
    // restarted): chat apps already playing get moved over too
    if (!(chatSinks - m_chatSinks).isEmpty())
        m_seen.clear();
    m_chatSinks = chatSinks;

    QList<Stream> streams;
    QSet<int> present;
    for (const auto &value : QJsonDocument::fromJson(inputsJson).array()) {
        const auto input = value.toObject();
        const auto props = input.value(u"properties"_s).toObject();
        const QString nodeName = props.value(u"node.name"_s).toString();
        const QString appName = props.value(u"application.name"_s).toString();
        const QString binary = props.value(u"application.process.binary"_s).toString();

        // Headroom's own Game, Chat and surround streams, and filters, aren't apps
        if (nodeName.startsWith(u"headsetkontrol-"_s) || nodeName.startsWith(u"effect_"_s) || (appName.isEmpty() && binary.isEmpty()))
            continue;
        // The screen reader's always-open stream isn't something to pick
        if (appName.startsWith(u"speech-dispatcher"_s))
            continue;

        Stream stream;
        stream.index = input.value(u"index"_s).toInt(-1);
        stream.sink = sinkNames.value(input.value(u"sink"_s).toInt(-1));
        if (auto move = m_moves.find(stream.index); move != m_moves.end()) {
            // Listed after the move ended: this is how it went
            if (move->running.isEmpty() && move->doneAt < listedAt)
                m_moves.erase(move);
            else
                stream.sink = move->sink;
        }
        stream.key = (binary.isEmpty() ? appName : binary).toLower();
        stream.name = appName.isEmpty() ? binary : appName;
        stream.iconName = props.value(u"application.icon_name"_s).toString();
        stream.matchText = {binary.toLower(),
                            appName.toLower(),
                            props.value(u"application.id"_s).toString().toLower(),
                            props.value(u"pipewire.access.portal.app_id"_s).toString().toLower()};
        present.insert(stream.index);
        streams.append(stream);

        if (m_seen.contains(stream.index))
            continue;
        m_seen.insert(stream.index);

        if (!HeadsetKontrolConfig::instance()->autoRouteChat() || !isChatApp(stream) || !stream.sink.startsWith(GamePrefix))
            continue;
        const QString chatSink = chatSinkFor(stream.sink);
        if (!m_chatSinks.contains(chatSink))
            continue;
        qCDebug(HEADROOM_CHAT) << "moving" << stream.name << "to" << chatSink;
        move(stream.index, chatSink);
        streams.last().sink = chatSink;
    }
    m_seen.intersect(present);
    m_moves.removeIf([&](const auto &move) {
        return !present.contains(move.key()) && move.value().running.isEmpty() && move.value().doneAt < listedAt;
    });
    m_streams = streams;

    // One entry per app, for the Chat Apps dialog
    QVariantList list;
    QSet<QString> listed;
    for (const auto &stream : std::as_const(m_streams)) {
        if (listed.contains(stream.key))
            continue;
        listed.insert(stream.key);
        bool inChat = false;
        for (const auto &other : std::as_const(m_streams)) {
            if (other.key == stream.key && other.sink.startsWith(ChatPrefix))
                inChat = true;
        }
        list.append(QVariantMap{{u"name"_s, stream.name},
                                {u"key"_s, stream.key},
                                {u"iconName"_s, stream.iconName},
                                {u"chat"_s, isChatApp(stream)},
                                {u"inChat"_s, inChat}});
    }
    if (list != m_streamList) {
        m_streamList = list;
        Q_EMIT streamsChanged();
    }
}

bool ChatRouter::isChatApp(const Stream &stream) const
{
    const QStringList apps = HeadsetKontrolConfig::instance()->chatApps();
    for (const QString &app : apps) {
        const QString needle = app.trimmed().toLower();
        if (needle.isEmpty())
            continue;
        for (const QString &text : stream.matchText) {
            if (!text.isEmpty() && text.contains(needle))
                return true;
        }
    }
    return false;
}

void ChatRouter::setAppIsChat(const QString &key, bool chat)
{
    auto config = HeadsetKontrolConfig::instance();
    QStringList apps = config->chatApps();
    if (chat) {
        if (!apps.contains(key, Qt::CaseInsensitive))
            apps.append(key);
    } else {
        // Whatever entries match this app come off the list
        Stream probe;
        for (const auto &stream : std::as_const(m_streams)) {
            if (stream.key == key)
                probe = stream;
        }
        apps.erase(std::remove_if(apps.begin(),
                                  apps.end(),
                                  [&](const QString &app) {
                                      const QString needle = app.trimmed().toLower();
                                      if (needle == key)
                                          return true;
                                      for (const QString &text : std::as_const(probe.matchText)) {
                                          if (!needle.isEmpty() && !text.isEmpty() && text.contains(needle))
                                              return true;
                                      }
                                      return false;
                                  }),
                   apps.end());
    }
    config->setChatApps(apps);
    moveApp(key, chat);
}

void ChatRouter::addApp(const QString &name)
{
    const QString app = name.trimmed().toLower();
    if (app.isEmpty())
        return;
    auto config = HeadsetKontrolConfig::instance();
    QStringList apps = config->chatApps();
    if (apps.contains(app, Qt::CaseInsensitive))
        return;
    apps.append(app);
    config->setChatApps(apps);
    // Move what it's playing now, if anything
    for (const auto &stream : std::as_const(m_streams)) {
        if (isChatApp(stream))
            moveApp(stream.key, true);
    }
}

void ChatRouter::removeApp(const QString &name)
{
    auto config = HeadsetKontrolConfig::instance();
    QStringList apps = config->chatApps();
    apps.removeAll(name);
    config->setChatApps(apps);
}

void ChatRouter::resetApps()
{
    auto config = HeadsetKontrolConfig::instance();
    config->findItem(u"ChatApps"_s)->setDefault();
    Q_EMIT config->ChatAppsChanged();
}

void ChatRouter::moveApp(const QString &key, bool toChat)
{
    for (auto &stream : m_streams) {
        if (stream.key != key)
            continue;
        // Where it went is kept, so a quick change back moves it again before the next look
        if (toChat && stream.sink.startsWith(GamePrefix) && m_chatSinks.contains(chatSinkFor(stream.sink))) {
            stream.sink = chatSinkFor(stream.sink);
            move(stream.index, stream.sink);
        } else if (!toChat && stream.sink.startsWith(ChatPrefix)) {
            stream.sink = gameSinkFor(stream.sink);
            move(stream.index, stream.sink);
        }
    }
    m_refreshTimer.start();
}

void ChatRouter::move(int index, const QString &sink)
{
    Move &move = m_moves[index];
    move.sink = sink;
    // Another move of this stream is under way: this one goes when it ends
    if (move.running.isEmpty())
        startMove(index, sink);
}

void ChatRouter::startMove(int index, const QString &sink)
{
    m_moves[index].running = sink;
    auto process = new QProcess(this);
    auto ended = [this, process, index, sink]() {
        process->deleteLater();
        auto move = m_moves.find(index);
        if (move == m_moves.end())
            return;
        move->running.clear();
        if (move->sink != sink) {
            startMove(index, move->sink);
            return;
        }
        move->doneAt = ++m_clock;
        // Have a look at how it went
        m_refreshTimer.start();
    };
    connect(process, &QProcess::finished, this, ended);
    connect(process, &QProcess::errorOccurred, this, [ended](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            ended();
    });
    process->start(u"pactl"_s, {u"move-sink-input"_s, QString::number(index), sink});
}

QString ChatRouter::chatSinkFor(const QString &gameSink)
{
    return ChatPrefix + gameSink.mid(GamePrefix.size());
}

QString ChatRouter::gameSinkFor(const QString &chatSink)
{
    return GamePrefix + chatSink.mid(ChatPrefix.size());
}
