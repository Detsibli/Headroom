#include "migration.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>

using namespace Qt::Literals::StringLiterals;

namespace
{
constexpr auto OldName = "headsetkontrol"_L1;
constexpr auto NewName = "headroom"_L1;

QByteArray readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool writeAll(const QString &path, const QByteArray &data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(data) == data.size();
}

// Copies a text file, pointing paths into the old data folder at the new one
void copyRewritten(const QString &from, const QString &to, const QString &oldData, const QString &newData)
{
    if (!QFile::exists(from) || QFile::exists(to))
        return;
    QByteArray data = readAll(from);
    data.replace(oldData.toUtf8(), newData.toUtf8());
    data.replace("Written by HeadsetKontrol", "Written by Headroom");
    writeAll(to, data);
}
}

void migrateFromHeadsetKontrol()
{
    const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    const QString state = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);

    const QString oldRc = config + u"/"_s + OldName + u"rc"_s;
    const QString newRc = config + u"/"_s + NewName + u"rc"_s;
    if (QFile::exists(newRc) || !QFile::exists(oldRc))
        return;

    // Sound profiles (HeSuVi downloads and imports)
    const QString oldData = data + u"/"_s + OldName;
    const QString newData = data + u"/"_s + NewName;
    if (QFileInfo::exists(oldData) && !QFileInfo::exists(newData))
        QDir().rename(oldData, newData);
    const QString dataPath = QFileInfo::exists(newData) ? newData : oldData;

    copyRewritten(oldRc, newRc, oldData, dataPath);
    copyRewritten(state + u"/"_s + OldName + u"staterc"_s, state + u"/"_s + NewName + u"staterc"_s, oldData, dataPath);
    copyRewritten(config + u"/"_s + OldName + u".notifyrc"_s, config + u"/"_s + NewName + u".notifyrc"_s, oldData, dataPath);

    // Surround and Game/Chat outputs: same outputs, new file names, profiles in the new folder
    const QDir pipewire(config + u"/pipewire/filter-chain.conf.d"_s);
    const auto confs = pipewire.entryList({OldName + u"-surround-*.conf"_s, OldName + u"-gamechat-*.conf"_s}, QDir::Files);
    for (const auto &name : confs) {
        const QString from = pipewire.filePath(name);
        const QString to = pipewire.filePath(QString(name).replace(OldName, NewName));
        copyRewritten(from, to, oldData, dataPath);
        if (QFile::exists(to))
            QFile::remove(from);
    }

    // Start with the system as Headroom instead, if that was turned on
    QFile::remove(config + u"/autostart/"_s + OldName + u".desktop"_s);
}
