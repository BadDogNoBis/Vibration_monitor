#pragma once

#include <stdint.h>

#include "acceleration_sample.h"

struct VibrationFeatureResult
{
    float rmsAmplitudeG;
    float peakAmplitudeG;
    uint32_t sampleTimeMs;
};

namespace VibrationFeatures
{
void reset(uint32_t windowStartedAtMs);
float calculateAmplitudeG(const AccelerationSample &sample);
bool addSample(const AccelerationSample &sample,
               uint32_t sampleTimeMs,
               VibrationFeatureResult &result);
} // namespace VibrationFeatures
