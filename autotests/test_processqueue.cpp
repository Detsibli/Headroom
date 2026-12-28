// The queue that runs HeadsetControl one run at a time.

#include "processqueue.h"
#include "testenv.h"

#include <QSignalSpy>
#include <QtTest>

using namespace Qt::Literals::StringLiterals;

class TestProcessQueue : public QObject
{
    Q_OBJECT

public:
    static void initMain()
    {
        TestEnv::setUp();
    }

private Q_SLOTS:
    void runsOneAfterAnotherInOrder()
    {
        ProcessQueue queue;
        QSignalSpy output(&queue, &ProcessQueue::outputReady);
        QSignalSpy running(&queue, &ProcessQueue::runningChanged);
        queue.addProcess(u"sh"_s, {u"-c"_s, u"sleep 0.2; echo first"_s});
        queue.addProcess(u"sh"_s, {u"-c"_s, u"echo second"_s});
        queue.start();
        QVERIFY(queue.isRunning());
        QCOMPARE(queue.runningProcess(), 1);

        QTRY_COMPARE(output.count(), 2);
        QCOMPARE(output.at(0).first().toByteArray(), QByteArray("first\n"));
        QCOMPARE(output.at(1).first().toByteArray(), QByteArray("second\n"));
        QTRY_VERIFY(!queue.isRunning());
        QCOMPARE(running.first().first().toBool(), true);
        QCOMPARE(running.last().first().toBool(), false);
    }

    void aMissingProgram()
    {
        ProcessQueue queue;
        QSignalSpy errors(&queue, &ProcessQueue::errorOccurred);
        QSignalSpy output(&queue, &ProcessQueue::outputReady);
        queue.addProcess(u"/nonexistent/headsetcontrol"_s, {});
        queue.start();
        QTRY_COMPARE(errors.count(), 1);
        QVERIFY(errors.first().first().toString().startsWith(u"headsetcontrol process error:"_s));
        // Its output is empty, so the caller knows nothing came back
        QCOMPARE(output.count(), 1);
        QVERIFY(output.first().first().toByteArray().isEmpty());
    }

    void aCrash()
    {
        // Killed rather than crashed, so the system's crash reporter isn't set off
        ProcessQueue queue;
        QSignalSpy errors(&queue, &ProcessQueue::errorOccurred);
        queue.addProcess(u"sh"_s, {u"-c"_s, u"echo broken >&2; kill -KILL $$"_s});
        queue.start();
        QTRY_VERIFY(errors.count() >= 1);
    }

    void aFailedRun()
    {
        // A run that printed nothing and exited badly says why
        ProcessQueue queue;
        QSignalSpy errors(&queue, &ProcessQueue::errorOccurred);
        QSignalSpy output(&queue, &ProcessQueue::outputReady);
        queue.addProcess(u"sh"_s, {u"-c"_s, u"echo 'hid error' >&2; exit 2"_s});
        queue.start();
        QTRY_COMPARE(output.count(), 1);
        QCOMPARE(errors.count(), 1);
        QVERIFY2(errors.first().first().toString().contains(u"hid error"_s), qPrintable(errors.first().first().toString()));
        QTRY_VERIFY(!queue.isRunning());
    }

    void noHeadsetIsNoError()
    {
        // HeadsetControl exits with 1 when it finds no headset, but still prints its findings
        ProcessQueue queue;
        QSignalSpy errors(&queue, &ProcessQueue::errorOccurred);
        QSignalSpy output(&queue, &ProcessQueue::outputReady);
        queue.addProcess(u"sh"_s, {u"-c"_s, u"echo '{\"device_count\": 0}'; exit 1"_s});
        queue.start();
        QTRY_COMPARE(output.count(), 1);
        QCOMPARE(errors.count(), 0);
        QVERIFY(!output.first().first().toByteArray().isEmpty());
    }

    void aCrashIsReportedOnce()
    {
        ProcessQueue queue;
        QSignalSpy errors(&queue, &ProcessQueue::errorOccurred);
        QSignalSpy output(&queue, &ProcessQueue::outputReady);
        queue.addProcess(u"sh"_s, {u"-c"_s, u"kill -KILL $$"_s});
        queue.start();
        QTRY_COMPARE(output.count(), 1);
        QTest::qWait(300);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(output.count(), 1);
    }

    void aRunStartedJustAsTheLastEndsIsKept()
    {
        // A run that's added before the finished one is cleaned up, as a busy
        // machine does it, still runs to the end: here it carries a setting
        ProcessQueue queue;
        QSignalSpy errors(&queue, &ProcessQueue::errorOccurred);
        QSignalSpy output(&queue, &ProcessQueue::outputReady);
        connect(&queue, &ProcessQueue::outputReady, this, [&queue](const QByteArray &data) {
            if (data == "first\n") {
                queue.addProcess(u"sh"_s, {u"-c"_s, u"sleep 0.2; echo second"_s});
                queue.start();
            }
        });
        queue.addProcess(u"sh"_s, {u"-c"_s, u"echo first"_s});
        queue.start();
        QTRY_COMPARE(output.count(), 2);
        QCOMPARE(output.at(1).first().toByteArray(), QByteArray("second\n"));
        QCOMPARE(errors.count(), 0);
        QTRY_VERIFY(!queue.isRunning());
    }

    void stopEndsWhatIsRunning()
    {
        ProcessQueue queue;
        queue.addProcess(u"sleep"_s, {u"30"_s});
        queue.start();
        QTRY_COMPARE(queue.runningProcess(), 1);
        queue.stop();
        QVERIFY(!queue.isRunning());
        QTRY_COMPARE(queue.runningProcess(), 0);
    }

    void stoppingIsNoError()
    {
        // Pausing updates mid-run reports nothing: no crash, no empty findings
        ProcessQueue queue;
        QSignalSpy errors(&queue, &ProcessQueue::errorOccurred);
        QSignalSpy output(&queue, &ProcessQueue::outputReady);
        queue.addProcess(u"sleep"_s, {u"5"_s});
        queue.start();
        QTRY_COMPARE(queue.runningProcess(), 1);
        queue.stop();
        QTRY_COMPARE(queue.runningProcess(), 0);
        QTest::qWait(300);
        QCOMPARE(errors.count(), 0);
        QCOMPARE(output.count(), 0);
    }

    void clearDropsWhatIsWaiting()
    {
        ProcessQueue queue;
        QSignalSpy output(&queue, &ProcessQueue::outputReady);
        queue.addProcess(u"sh"_s, {u"-c"_s, u"echo one"_s});
        queue.addProcess(u"sh"_s, {u"-c"_s, u"echo two"_s});
        queue.clear();
        queue.start();
        QTest::qWait(300);
        QCOMPARE(output.count(), 0);
    }
};

QTEST_GUILESS_MAIN(TestProcessQueue)
#include "test_processqueue.moc"
