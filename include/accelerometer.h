#pragma once

#include <stdint.h>

namespace Accelerometer
{
void begin();
void update();
bool takeLatestVibration(float &rmsAmplitudeG,
                         float &peakAmplitudeG,
                         uint32_t &sampleTimeMs);
} // namespace Accelerometer
