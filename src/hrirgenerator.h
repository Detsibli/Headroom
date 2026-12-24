#ifndef HRIRGENERATOR_H
#define HRIRGENERATOR_H

#include <QString>

namespace HrirGenerator
{
/**
 * Number of channels in a HeSuVi-layout HRIR file, which is what the
 * PipeWire virtual surround filter graph expects.
 */
constexpr int HesuviChannels = 14;

/**
 * Writes a 14-channel HeSuVi-layout HRIR (48 kHz, 32-bit float WAV) built
 * from a spherical head model (Brown & Duda, 1998): interaural time
 * difference from Woodworth's formula, a first-order head-shadow filter per
 * ear, a mild high-frequency cut for rear speakers and a few early
 * reflections to help sounds feel outside the head.
 *
 * It needs no measured data, so it can ship with the app. Measured HRIRs
 * (for example from HeSuVi) sound more natural and can be imported instead.
 */
bool writeSphericalHeadHrir(const QString &path, QString *error = nullptr);

/**
 * Returns the channel count of a WAV file, or -1 if it is not a readable WAV.
 */
int wavChannelCount(const QString &path);
}

#endif // HRIRGENERATOR_H
