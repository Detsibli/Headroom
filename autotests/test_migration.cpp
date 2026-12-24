// Moving over from HeadsetKontrol, Headroom's old name: settings, sound
// profiles, notification choices, surround and Game/Chat outputs, autostart.

#include "migration.h"
#include "testenv.h"

#include <QtTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(data);
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QString config(const QString &name)
{
    return TestEnv::configHome() + u'/' + name;
}

QString data(const QString &name)
{
    return TestEnv::dataHome() + u'/' + name;
}

QString state(const QString &name)
{
    return qEnvironmentVariable("XDG_STATE_HOME") + u'/' + name;
}
}

class TestMigration : public QObject
{
    Q_OBJECT

public:
    static void initMain()
    {
        TestEnv::setUp();
    }

private Q_SLOTS:
    void init()
    {
        for (const QString &path : {config(u""_s), data(u""_s), state(u""_s)}) {
            QDir dir(path);
            dir.removeRecursively();
            QDir().mkpath(path);
        }
    }

    void everythingMovesOver()
    {
        const QByteArray oldData = data(u"headsetkontrol"_s).toUtf8();
        writeFile(config(u"headsetkontrolrc"_s), "[General]\nSurroundProfile=" + oldData + "/hesuvi/dh.wav\n");
        writeFile(state(u"headsetkontrolstaterc"_s), "[Window]\nWidth=800\n");
        writeFile(config(u"headsetkontrol.notifyrc"_s), "[Event/batteryLow]\nAction=Popup\n");
        writeFile(data(u"headsetkontrol/hesuvi/dh.wav"_s), "wav");
        writeFile(config(u"pipewire/filter-chain.conf.d/headsetkontrol-surround-046d-0b1f.conf"_s),
                  "# Written by HeadsetKontrol\nfilename = \"" + oldData + "/hesuvi/dh.wav\"\n");
        writeFile(config(u"pipewire/filter-chain.conf.d/headsetkontrol-gamechat-046d-0b1f.conf"_s), "# Written by HeadsetKontrol\n");
        writeFile(config(u"pipewire/filter-chain.conf.d/someone-elses.conf"_s), "# not ours\n");
        writeFile(config(u"autostart/headsetkontrol.desktop"_s), "[Desktop Entry]\nExec=headsetkontrol\n");

        migrateFromHeadsetKontrol();

        const QByteArray newData = data(u"headroom"_s).toUtf8();
        QCOMPARE(readFile(config(u"headroomrc"_s)), "[General]\nSurroundProfile=" + newData + "/hesuvi/dh.wav\n");
        QCOMPARE(readFile(state(u"headroomstaterc"_s)), QByteArray("[Window]\nWidth=800\n"));
        QCOMPARE(readFile(config(u"headroom.notifyrc"_s)), QByteArray("[Event/batteryLow]\nAction=Popup\n"));
        // Sound profiles move, not copy: they can be big
        QVERIFY(QFile::exists(data(u"headroom/hesuvi/dh.wav"_s)));
        QVERIFY(!QFileInfo::exists(data(u"headsetkontrol"_s)));

        const QString pipewire = config(u"pipewire/filter-chain.conf.d/"_s);
        QCOMPARE(readFile(pipewire + u"headroom-surround-046d-0b1f.conf"_s), "# Written by Headroom\nfilename = \"" + newData + "/hesuvi/dh.wav\"\n");
        QVERIFY(QFile::exists(pipewire + u"headroom-gamechat-046d-0b1f.conf"_s));
        QVERIFY(!QFile::exists(pipewire + u"headsetkontrol-surround-046d-0b1f.conf"_s));
        QVERIFY(!QFile::exists(pipewire + u"headsetkontrol-gamechat-046d-0b1f.conf"_s));
        QVERIFY(QFile::exists(pipewire + u"someone-elses.conf"_s));

        // The old autostart entry goes; Headroom writes its own when it starts
        QVERIFY(!QFile::exists(config(u"autostart/headsetkontrol.desktop"_s)));
        // The old settings stay, in case of going back
        QVERIFY(QFile::exists(config(u"headsetkontrolrc"_s)));
    }

    void onlyOnce()
    {
        writeFile(config(u"headsetkontrolrc"_s), "[General]\nUpdateRate=5000\n");
        writeFile(config(u"headroomrc"_s), "[General]\nUpdateRate=1000\n");
        writeFile(config(u"autostart/headsetkontrol.desktop"_s), "x");
        migrateFromHeadsetKontrol();
        QCOMPARE(readFile(config(u"headroomrc"_s)), QByteArray("[General]\nUpdateRate=1000\n"));
        QVERIFY(QFile::exists(config(u"autostart/headsetkontrol.desktop"_s)));
    }

    void nothingToMove()
    {
        migrateFromHeadsetKontrol();
        QVERIFY(!QFile::exists(config(u"headroomrc"_s)));
    }

    void dataAlreadyInTheNewPlace()
    {
        writeFile(config(u"headsetkontrolrc"_s), "[General]\n");
        writeFile(data(u"headsetkontrol/old.wav"_s), "old");
        writeFile(data(u"headroom/new.wav"_s), "new");
        migrateFromHeadsetKontrol();
        // Nothing is overwritten or merged
        QVERIFY(QFile::exists(data(u"headroom/new.wav"_s)));
        QVERIFY(!QFile::exists(data(u"headroom/old.wav"_s)));
        QVERIFY(QFile::exists(data(u"headsetkontrol/old.wav"_s)));
    }
};

QTEST_GUILESS_MAIN(TestMigration)
#include "test_migration.moc"
