// Takes the screenshots in screenshots/ for the README and the AppStream file:
//   cmake --build build-tests --target screenshots
//
// It runs the real Headroom once per picture, off screen, the way test_app does:
// in a private home, on a private D-Bus, with the fake HeadsetControl, pactl
// and systemctl. The fake headsets have USB IDs no real hardware uses, so
// Game/Chat mode never grabs the wheel of a headset that's plugged in.

#include "testenv.h"

#include <KConfig>
#include <KConfigGroup>

#include <QCoreApplication>
#include <QDir>
#include <QImage>
#include <QProcess>

using namespace Qt::Literals::StringLiterals;

namespace
{
struct Shot {
    QString file;
    QString show; // HEADROOM_SCREENSHOT_SHOW
    QString scheme;
    int scroll = 0;
    QString caption; // for the AppStream file
};

const QList<Shot> Shots = {
    {u"headsets"_s, QString(), u"dark"_s, 0, u"Every headset with its battery, and profiles to switch in one click"_s},
    {u"headset"_s, u"device"_s, u"dark"_s, 0, u"The volume wheel as a Game/Chat dial"_s},
    {u"headset-settings"_s, u"device"_s, u"dark"_s, 620, u"Lights, virtual surround and sidetone"_s},
    {u"chat-apps"_s, u"chatapps"_s, u"dark"_s, 0, u"Voice chat apps that move to Chat on their own"_s},
    {u"preferences"_s, u"preferences"_s, u"dark"_s, 0, u"Battery alerts, start-up and style"_s},
    {u"setup"_s, u"setup:wheel"_s, u"dark"_s, 0, u"A one-time setup on first start"_s},
};

// A G733 like the one this was made with, and a second headset; neither has real IDs
QJsonArray headsets()
{
    auto g733 = FakeHeadset::g733(72, u"BATTERY_AVAILABLE"_s);
    auto battery = g733.value(u"battery"_s).toObject();
    battery[u"time_to_empty_min"_s] = 590;
    g733[u"battery"_s] = battery;

    QJsonObject arctis{
        {u"status"_s, u"success"_s},
        {u"device"_s, u"SteelSeries Arctis Nova 7"_s},
        {u"vendor"_s, u"SteelSeries"_s},
        {u"product"_s, u"Arctis Nova 7"_s},
        {u"id_vendor"_s, u"0xf00b"_s},
        {u"id_product"_s, u"0xa00d"_s},
        {u"capabilities"_s, QJsonArray{u"CAP_SIDETONE"_s, u"CAP_BATTERY_STATUS"_s, u"CAP_CHATMIX_STATUS"_s}},
        {u"battery"_s, QJsonObject{{u"status"_s, u"BATTERY_CHARGING"_s}, {u"level"_s, 45}, {u"time_to_full_min"_s, 80}}},
        {u"chatmix"_s, 64},
    };
    return {g733, arctis};
}

void writeConfig()
{
    KConfig config(TestEnv::configHome() + u"/headroomrc"_s, KConfig::SimpleConfig);
    config.group(u"UserInterface"_s).writeEntry("SetupDone", true);
    // The program is the real one: tell it where the fake HeadsetControl is, so it
    // never finds a real one (PATH, or the one installed with Headroom)
    config.group(u"HeadsetControl"_s).writeEntry("ExecutablePath", QString(QStringLiteral(HEADROOM_FAKEBIN_DIR) + u"/headsetcontrol"_s));
    auto profiles = config.group(u"Profiles"_s);
    profiles.writeEntry("Order", QStringList{u"Profile-gaming"_s, u"Profile-calls"_s, u"Profile-night"_s});
    auto gaming = profiles.group(u"Profile-gaming"_s);
    gaming.writeEntry("Name", u"Gaming"_s);
    gaming.writeEntry("Icon", u"input-gaming"_s);
    gaming.writeEntry("WheelMode", u"game-chat"_s);
    gaming.writeEntry("Light", true);
    gaming.writeEntry("LightColor", u"#00b6ff"_s);
    gaming.writeEntry("Surround", true);
    auto calls = profiles.group(u"Profile-calls"_s);
    calls.writeEntry("Name", u"Calls"_s);
    calls.writeEntry("Icon", u"call-start"_s);
    calls.writeEntry("WheelMode", u"volume"_s);
    calls.writeEntry("Light", false);
    calls.writeEntry("Surround", false);
    auto night = profiles.group(u"Profile-night"_s);
    night.writeEntry("Name", u"Late night"_s);
    night.writeEntry("Icon", u"weather-clear-night"_s);
    night.writeEntry("WheelMode", u"volume"_s);
    night.writeEntry("Light", false);
    night.writeEntry("Sidetone", 64);
    // The G733's dial a little towards game
    config.group(u"0xf00b"_s).group(u"0xa00c"_s).writeEntry("WheelBalance", 3);
    config.sync();
}

// Runs Headroom until it has saved the picture; false if it didn't
bool run(const QString &app, const QStringList &arguments, const QString &picture, const Shot &shot)
{
    QProcess process;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert(u"HEADROOM_SCREENSHOT"_s, picture);
    env.insert(u"HEADROOM_SCREENSHOT_SHOW"_s, shot.show);
    env.insert(u"HEADROOM_SCREENSHOT_SCHEME"_s, shot.scheme);
    env.insert(u"HEADROOM_SCREENSHOT_SCROLL"_s, QString::number(shot.scroll));
    env.insert(u"HEADROOM_SCREENSHOT_SIZE"_s, u"640x880"_s);
    // Sharp on high-resolution screens
    env.insert(u"QT_SCALE_FACTOR"_s, u"2"_s);
    process.setProcessEnvironment(env);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(app, arguments);
    if (!process.waitForFinished(60000)) {
        process.kill();
        process.waitForFinished();
    }
    const QByteArray output = process.readAll();
    if (qEnvironmentVariableIsSet("HEADROOM_SCREENSHOTS_VERBOSE"))
        printf("%s\n", output.constData());
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0 || QImage(picture).isNull()) {
        qWarning().noquote() << "Headroom didn't save" << picture << "\n" << output.right(3000);
        return false;
    }
    return true;
}
}

int main(int argc, char **argv)
{
    TestEnv::setUp();
    QCoreApplication app(argc, argv);

    const QString appBinary = QStringLiteral(HEADROOM_APP_BINARY);
    const QString outDir = app.arguments().value(1, QStringLiteral(HEADROOM_SOURCE_DIR) + u"/screenshots"_s);
    QDir().mkpath(outDir);

    // The real program reads the real /sys/class/input: no real device may have the fakes' IDs
    const QDir inputs(u"/sys/class/input"_s);
    for (const auto &entry : inputs.entryList({u"event*"_s}, QDir::Dirs | QDir::System)) {
        QFile vendor(inputs.filePath(entry) + u"/device/id/vendor"_s);
        if (vendor.open(QIODevice::ReadOnly) && vendor.readAll().trimmed() == "f00b") {
            qCritical("A real input device has the fake headsets' vendor ID f00b: not taking screenshots");
            return 1;
        }
    }

    FakeAudio::reset();
    // The second headset gets an audio output of its own, so profiles cover both
    auto audio = FakeAudio::state();
    auto sinks = audio.value(u"sinks"_s).toArray();
    sinks.append(QJsonObject{
        {u"index"_s, 52},
        {u"name"_s, u"alsa_output.usb-SteelSeries_Arctis_Nova_7-00.analog-stereo"_s},
        {u"description"_s, u"Arctis Nova 7 Analog Stereo"_s},
        {u"properties"_s, QJsonObject{{u"device.vendor.id"_s, u"0xf00b"_s}, {u"device.product.id"_s, u"0xa00d"_s}}},
    });
    audio[u"sinks"_s] = sinks;
    FakeAudio::write(audio);
    FakeHeadset::setDevices(headsets());
    writeConfig();

    // Switch to the Gaming profile first: Game/Chat and surround go on and stay on
    const QString warmUp = TestEnv::scratch() + u"/warm-up.png"_s;
    if (!run(appBinary, {u"--profile"_s, u"Gaming"_s}, warmUp, Shots.first()))
        return 1;
    // Something playing through Game: a game, and a call Headroom moves to Chat
    FakeAudio::addStream(u"Counter-Strike 2"_s, u"cs2"_s, u"headsetkontrol-game-f00b-a00c"_s);
    FakeAudio::addStream(u"Discord"_s, u"Discord"_s, u"headsetkontrol-game-f00b-a00c"_s);

    for (const auto &shot : Shots) {
        const QString picture = outDir + u'/' + shot.file + u".png"_s;
        if (!run(appBinary, {}, picture, shot))
            return 1;
        printf("%s\n", qPrintable(picture));
    }
    return 0;
}
