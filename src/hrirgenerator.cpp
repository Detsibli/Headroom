#include "hrirgenerator.h"

#include <QDataStream>
#include <QFile>
#include <QSaveFile>

#include <KLocalizedString>

#include <array>
#include <cmath>
#include <vector>

namespace
{
constexpr int SampleRate = 48000;
constexpr int Length = 1024; // ~21 ms, enough for the early reflections

constexpr double Pi = 3.14159265358979323846;
constexpr double HeadRadius = 0.0875; // metres
constexpr double SpeedOfSound = 343.0; // metres per second

// Head-shadow filter parameters from Brown & Duda
constexpr double AlphaMin = 0.1;
constexpr double ThetaMin = 150.0; // degrees

// Gain applied to every impulse response so a full 7.1 mix does not clip
constexpr double OutputGain = 0.5;

enum class Ear { Left, Right };

struct Channel {
    double azimuth; // degrees, 0 = front, positive = left
    Ear ear;
};

// 7.1 speaker angles
constexpr double Front = 30.0;
constexpr double Side = 95.0;
constexpr double Rear = 145.0;

// HeSuVi 14-channel order, as used by PipeWire's sink-virtual-surround-7.1-hesuvi.conf
constexpr std::array<Channel, HrirGenerator::HesuviChannels> Channels{{
    {Front, Ear::Left}, // 0  FL -> left ear
    {Front, Ear::Right}, // 1  FL -> right ear
    {Side, Ear::Left}, // 2  SL -> left ear
    {Side, Ear::Right}, // 3  SL -> right ear
    {Rear, Ear::Left}, // 4  RL -> left ear
    {Rear, Ear::Right}, // 5  RL -> right ear
    {0.0, Ear::Left}, // 6  FC -> left ear
    {-Front, Ear::Right}, // 7  FR -> right ear
    {-Front, Ear::Left}, // 8  FR -> left ear
    {-Side, Ear::Right}, // 9  SR -> right ear
    {-Side, Ear::Left}, // 10 SR -> left ear
    {-Rear, Ear::Right}, // 11 RR -> right ear
    {-Rear, Ear::Left}, // 12 RR -> left ear
    {0.0, Ear::Right}, // 13 FC -> right ear
}};

struct Reflection {
    double delayMs;
    double gain;
};

// Slightly different reflection patterns per ear keep the two ears decorrelated
constexpr std::array<Reflection, 4> LeftReflections{{{5.3, 0.22}, {8.9, 0.15}, {13.1, 0.10}, {17.7, 0.06}}};
constexpr std::array<Reflection, 4> RightReflections{{{5.9, 0.22}, {9.7, 0.15}, {12.4, 0.10}, {18.3, 0.06}}};

double toRadians(double degrees)
{
    return degrees * Pi / 180.0;
}

// Angle between the source and the ear's axis, 0..180 degrees
double incidenceAngle(double azimuth, Ear ear)
{
    const double earAzimuth = ear == Ear::Left ? 90.0 : -90.0;
    double diff = std::fmod(std::abs(azimuth - earAzimuth), 360.0);
    if (diff > 180.0)
        diff = 360.0 - diff;
    return diff;
}

// Woodworth's formula, shifted so the nearest possible arrival is at zero
double arrivalDelaySeconds(double theta)
{
    const double t = toRadians(theta);
    const double base = HeadRadius / SpeedOfSound;
    const double delay = theta < 90.0 ? -base * std::cos(t) : base * (t - Pi / 2.0);
    return base + delay;
}

double sinc(double x)
{
    if (std::abs(x) < 1e-9)
        return 1.0;
    return std::sin(Pi * x) / (Pi * x);
}

// Adds a band-limited impulse at a fractional sample position (Lanczos, 8 taps a side)
void addImpulse(std::vector<double> &buffer, double position, double gain)
{
    constexpr int Taps = 8;
    const int centre = static_cast<int>(std::floor(position));
    for (int n = centre - Taps + 1; n <= centre + Taps; ++n) {
        if (n < 0 || n >= static_cast<int>(buffer.size()))
            continue;
        const double x = n - position;
        buffer[n] += gain * sinc(x) * sinc(x / Taps);
    }
}

// First-order head-shadow filter, bilinear transform of
// H(s) = (1 + alpha * s / (2 w0)) / (1 + s / (2 w0)), w0 = c / a
void applyHeadShadow(std::vector<double> &buffer, double theta)
{
    const double alpha = (1.0 + AlphaMin / 2.0) + (1.0 - AlphaMin / 2.0) * std::cos(theta / ThetaMin * Pi);
    const double w0 = SpeedOfSound / HeadRadius;
    const double k = SampleRate / w0;

    const double b0 = 1.0 + alpha * k;
    const double b1 = 1.0 - alpha * k;
    const double a0 = 1.0 + k;
    const double a1 = 1.0 - k;

    double previousIn = 0.0;
    double previousOut = 0.0;
    for (double &sample : buffer) {
        const double in = sample;
        const double out = (b0 * in + b1 * previousIn - a1 * previousOut) / a0;
        previousIn = in;
        previousOut = out;
        sample = out;
    }
}

// Sounds from behind lose some treble to the outer ear; blend in a one-pole low-pass
void applyRearCue(std::vector<double> &buffer, double azimuth)
{
    const double amount = std::abs(azimuth) > 90.0 ? 0.5 : 0.0;
    if (amount <= 0.0)
        return;

    const double cutoff = 7000.0;
    const double coefficient = std::exp(-2.0 * Pi * cutoff / SampleRate);
    double state = 0.0;
    for (double &sample : buffer) {
        state = (1.0 - coefficient) * sample + coefficient * state;
        sample = (1.0 - amount) * sample + amount * state;
    }
}

std::vector<double> impulseResponse(const Channel &channel)
{
    const double theta = incidenceAngle(channel.azimuth, channel.ear);
    const double directPosition = 8.0 + arrivalDelaySeconds(theta) * SampleRate;

    std::vector<double> buffer(Length, 0.0);
    addImpulse(buffer, directPosition, 1.0);

    const auto &reflections = channel.ear == Ear::Left ? LeftReflections : RightReflections;
    for (const auto &reflection : reflections) {
        addImpulse(buffer, directPosition + reflection.delayMs * SampleRate / 1000.0, reflection.gain);
    }

    applyHeadShadow(buffer, theta);
    applyRearCue(buffer, channel.azimuth);

    for (double &sample : buffer)
        sample *= OutputGain;

    return buffer;
}

template<typename T>
void writeLE(QDataStream &stream, T value)
{
    stream << value;
}
}

namespace HrirGenerator
{
bool writeSphericalHeadHrir(const QString &path, QString *error)
{
    std::array<std::vector<double>, HesuviChannels> responses;
    for (int i = 0; i < HesuviChannels; ++i)
        responses[i] = impulseResponse(Channels[i]);

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = i18nc("@info", "Could not write %1: %2", path, file.errorString());
        return false;
    }

    constexpr quint16 FormatIeeeFloat = 3;
    constexpr quint16 BitsPerSample = 32;
    constexpr quint16 BlockAlign = HesuviChannels * BitsPerSample / 8;
    constexpr quint32 DataSize = Length * BlockAlign;

    QDataStream stream(&file);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream.setFloatingPointPrecision(QDataStream::SinglePrecision);

    stream.writeRawData("RIFF", 4);
    writeLE<quint32>(stream, 4 + (8 + 16) + (8 + 4) + (8 + DataSize));
    stream.writeRawData("WAVE", 4);

    stream.writeRawData("fmt ", 4);
    writeLE<quint32>(stream, 16);
    writeLE<quint16>(stream, FormatIeeeFloat);
    writeLE<quint16>(stream, HesuviChannels);
    writeLE<quint32>(stream, SampleRate);
    writeLE<quint32>(stream, SampleRate * BlockAlign);
    writeLE<quint16>(stream, BlockAlign);
    writeLE<quint16>(stream, BitsPerSample);

    // Non-PCM WAV files should carry a fact chunk with the frame count
    stream.writeRawData("fact", 4);
    writeLE<quint32>(stream, 4);
    writeLE<quint32>(stream, Length);

    stream.writeRawData("data", 4);
    writeLE<quint32>(stream, DataSize);
    for (int n = 0; n < Length; ++n) {
        for (int c = 0; c < HesuviChannels; ++c)
            stream << static_cast<float>(responses[c][n]);
    }

    if (stream.status() != QDataStream::Ok || !file.commit()) {
        if (error)
            *error = i18nc("@info", "Could not write %1: %2", path, file.errorString());
        return false;
    }
    return true;
}

int wavChannelCount(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return -1;

    QDataStream stream(&file);
    stream.setByteOrder(QDataStream::LittleEndian);

    char tag[4];
    quint32 size = 0;
    if (stream.readRawData(tag, 4) != 4 || qstrncmp(tag, "RIFF", 4) != 0)
        return -1;
    stream >> size;
    if (stream.readRawData(tag, 4) != 4 || qstrncmp(tag, "WAVE", 4) != 0)
        return -1;

    // Walk the chunks until "fmt "
    while (!stream.atEnd()) {
        if (stream.readRawData(tag, 4) != 4)
            return -1;
        stream >> size;
        if (stream.status() != QDataStream::Ok)
            return -1;

        if (qstrncmp(tag, "fmt ", 4) == 0) {
            quint16 format = 0;
            quint16 channels = 0;
            stream >> format >> channels;
            return stream.status() == QDataStream::Ok ? channels : -1;
        }

        // Chunks are padded to an even size
        if (!file.seek(file.pos() + size + (size & 1)))
            return -1;
    }
    return -1;
}
}
