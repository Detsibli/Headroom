// The built-in surround profile: a 14-channel HeSuVi-style HRIR made from a
// spherical-head model, and the WAV reader that checks imported profiles.

#include "hrirgenerator.h"
#include "testenv.h"

#include <QDataStream>
#include <QFile>
#include <QtTest>

#include <cmath>

using namespace Qt::Literals::StringLiterals;

namespace
{
struct Wav {
    quint16 format = 0;
    quint16 channels = 0;
    quint32 sampleRate = 0;
    quint16 bits = 0;
    QList<QList<float>> samples; // per channel
};

// Reads the generator's own layout: RIFF, fmt, fact, data
bool readWav(const QString &path, Wav *wav)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QDataStream stream(&file);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream.setFloatingPointPrecision(QDataStream::SinglePrecision);

    char tag[4];
    quint32 size;
    stream.readRawData(tag, 4);
    stream >> size;
    stream.readRawData(tag, 4);
    while (!stream.atEnd()) {
        stream.readRawData(tag, 4);
        stream >> size;
        const QByteArray name(tag, 4);
        if (name == "fmt ") {
            quint32 byteRate;
            quint16 blockAlign;
            stream >> wav->format >> wav->channels >> wav->sampleRate >> byteRate >> blockAlign >> wav->bits;
        } else if (name == "data") {
            const int frames = size / (wav->channels * wav->bits / 8);
            wav->samples.resize(wav->channels);
            for (int n = 0; n < frames; ++n) {
                for (int c = 0; c < wav->channels; ++c) {
                    float value;
                    stream >> value;
                    wav->samples[c].append(value);
                }
            }
        } else {
            stream.skipRawData(size);
        }
    }
    return stream.status() == QDataStream::Ok;
}

double energy(const QList<float> &samples)
{
    double sum = 0;
    for (float s : samples)
        sum += double(s) * s;
    return sum;
}

void writeBytes(const QString &path, const QByteArray &data)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(data);
}

// A plain PCM WAV header with the given channel count, optionally with a chunk before "fmt "
QByteArray pcmWav(quint16 channels, bool extraChunk = false)
{
    QByteArray data;
    QDataStream stream(&data, QIODevice::WriteOnly);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream.writeRawData("RIFF", 4);
    stream << quint32(0);
    stream.writeRawData("WAVE", 4);
    if (extraChunk) {
        stream.writeRawData("LIST", 4);
        stream << quint32(5);
        stream.writeRawData("INFOx\0", 6); // odd size, padded to even
    }
    stream.writeRawData("fmt ", 4);
    stream << quint32(16) << quint16(1) << channels << quint32(48000) << quint32(48000 * 2 * channels) << quint16(2 * channels) << quint16(16);
    stream.writeRawData("data", 4);
    stream << quint32(0);
    return data;
}
}

class TestHrirGenerator : public QObject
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
        m_path = TestEnv::scratch() + u"/builtin.wav"_s;
    }

    void writesFourteenChannelFloatWav()
    {
        QString error;
        QVERIFY2(HrirGenerator::writeSphericalHeadHrir(m_path, &error), qPrintable(error));
        QVERIFY(error.isEmpty());

        Wav wav;
        QVERIFY(readWav(m_path, &wav));
        QCOMPARE(wav.format, 3); // IEEE float
        QCOMPARE(wav.channels, HrirGenerator::HesuviChannels);
        QCOMPARE(wav.sampleRate, 48000u);
        QCOMPARE(wav.bits, 32);
        QCOMPARE(wav.samples.size(), 14);
        QCOMPARE(wav.samples.first().size(), 1024);
    }

    void samplesAreFiniteAndDoNotClip()
    {
        Wav wav;
        QVERIFY(readWav(m_path, &wav));
        for (const auto &channel : std::as_const(wav.samples)) {
            QVERIFY(energy(channel) > 0); // every speaker reaches every ear
            for (float s : channel) {
                QVERIFY(std::isfinite(s));
                QVERIFY(std::abs(s) <= 1.0f);
            }
        }
    }

    void nearEarIsLouderThanFarEar()
    {
        // HeSuVi order starts FL→left ear, FL→right ear (the surround config's convFL_L, convFL_R)
        Wav wav;
        QVERIFY(readWav(m_path, &wav));
        QVERIFY(energy(wav.samples[0]) > energy(wav.samples[1]));
    }

    void isTheSameEveryTime()
    {
        const QString again = TestEnv::scratch() + u"/builtin-again.wav"_s;
        QVERIFY(HrirGenerator::writeSphericalHeadHrir(again));
        QFile a(m_path), b(again);
        QVERIFY(a.open(QIODevice::ReadOnly) && b.open(QIODevice::ReadOnly));
        QCOMPARE(a.readAll(), b.readAll());
    }

    void failsWithAnErrorWhenItCannotWrite()
    {
        QString error;
        QVERIFY(!HrirGenerator::writeSphericalHeadHrir(u"/nonexistent-folder/x.wav"_s, &error));
        QVERIFY(error.contains(u"/nonexistent-folder/x.wav"_s));
    }

    void channelCountOfImportedFiles_data()
    {
        QTest::addColumn<QByteArray>("contents");
        QTest::addColumn<int>("channels");
        QTest::newRow("stereo") << pcmWav(2) << 2;
        QTest::newRow("14 channels") << pcmWav(14) << 14;
        QTest::newRow("chunk before fmt") << pcmWav(14, true) << 14;
        QTest::newRow("not a WAV") << QByteArray("ID3 this is an mp3") << -1;
        QTest::newRow("RIFF but not WAVE") << QByteArray("RIFF\0\0\0\0AVI ", 12) << -1;
        QTest::newRow("cut short") << pcmWav(14).left(20) << -1;
        QTest::newRow("empty") << QByteArray() << -1;
    }

    void channelCountOfImportedFiles()
    {
        QFETCH(QByteArray, contents);
        QFETCH(int, channels);
        const QString path = TestEnv::scratch() + u"/imported.wav"_s;
        writeBytes(path, contents);
        QCOMPARE(HrirGenerator::wavChannelCount(path), channels);
    }

    void channelCountOfMissingFile()
    {
        QCOMPARE(HrirGenerator::wavChannelCount(u"/nonexistent.wav"_s), -1);
    }

private:
    QString m_path;
};

QTEST_MAIN(TestHrirGenerator)
#include "test_hrirgenerator.moc"
