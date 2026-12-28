#include "processqueue.h"

#include <KLocalizedString>

#include <QTimer>

using namespace Qt::Literals::StringLiterals;

ProcessQueue::ProcessQueue(QObject *parent)
    : QObject{parent}
    , m_running{false}
{
}

ProcessQueue::~ProcessQueue()
{
    clear();
    stop();
}

void ProcessQueue::addProcess(const QString &processPath, const QStringList &arguments)
{
    QProcess *p_process = new QProcess(this);
    p_process->setProgram(processPath);
    p_process->setArguments(arguments);
    m_queue.enqueue(p_process);
}

bool ProcessQueue::isRunning() const
{
    return m_running;
}

int ProcessQueue::runningProcess()
{
    int count = 0;
    auto children = findChildren<QProcess *>();
    for (const auto &child : std::as_const(children))
        if (child->state() != QProcess::NotRunning)
            ++count;
    return count;
}

void ProcessQueue::start()
{
    while (!m_queue.isEmpty() && runningProcess() < 1) {
        QProcess *p_process = m_queue.dequeue();
        m_outputData.clear();

        connect(p_process, &QProcess::readyReadStandardOutput, this, [=]() {
            m_outputData += p_process->readAllStandardOutput();
        });

        connect(p_process, &QProcess::finished, this, [=](int exitCode, QProcess::ExitStatus exitStatus) {
            const QString details = QString::fromUtf8(p_process->readAllStandardError()).trimmed();
            QString error;
            if (exitStatus != QProcess::NormalExit) {
                error = details.isEmpty() ? i18nc("@info:shell", "headsetcontrol crashed.") : i18nc("@info:shell", "headsetcontrol crashed: %1", details);
            } else if (exitCode != 0 && m_outputData.trimmed().isEmpty()) {
                // With no headset it exits with 1 too, but still prints its findings:
                // only a run that printed nothing failed
                error = details.isEmpty() ? i18nc("@info:shell", "headsetcontrol exit with code %1.", exitCode)
                                          : i18nc("@info:shell", "headsetcontrol exit with code %1: %2", exitCode, details);
            }
            if (!error.isEmpty()) {
                qWarning().noquote() << error;
                Q_EMIT errorOccurred(error);
                Q_EMIT outputReady({});
            } else {
                Q_EMIT outputReady(m_outputData);
            }

            p_process->deleteLater();
        });

        connect(p_process, &QProcess::errorOccurred, this, [=](QProcess::ProcessError error) {
            // A crash, or a run that ended badly, is reported once it has finished
            if (error != QProcess::FailedToStart)
                return;
            auto errorStr = i18nc("@info:shell", "headsetcontrol process error: %1.", p_process->errorString());
            qWarning().noquote() << errorStr;
            Q_EMIT errorOccurred(errorStr);
            Q_EMIT outputReady({});
            p_process->deleteLater();
        });

        // A run is cleaned up a moment after it ends, and on a busy machine the
        // next one may have started by then: never stop that one here, or what
        // it was sending (a setting) is lost. Only an idle queue is no longer running
        connect(p_process, &QProcess::destroyed, this, [this]() {
            if (!m_queue.isEmpty())
                start();
            else if (runningProcess() == 0)
                setRunning(false);
        });

        setRunning(true);
        p_process->start();
    }
}

void ProcessQueue::stop()
{
    auto children = findChildren<QProcess *>();
    for (const auto &child : std::as_const(children)) {
        if (child->state() == QProcess::NotRunning)
            continue;
        // A run that's stopped isn't a crash, and has nothing to report
        // Nor does it hold up the next run: it leaves the queue and cleans up after itself
        disconnect(child, nullptr, this, nullptr);
        child->setParent(nullptr);
        connect(child, &QProcess::finished, child, &QObject::deleteLater);
        QTimer::singleShot(2000, child, &QProcess::kill);
        child->terminate();
    }
    setRunning(false);
}

void ProcessQueue::clear()
{
    m_queue.clear();
}

void ProcessQueue::setRunning(bool running)
{
    if (running != m_running) {
        m_running = running;
        Q_EMIT runningChanged(m_running);
    }
}
