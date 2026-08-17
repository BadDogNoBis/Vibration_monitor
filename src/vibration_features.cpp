#include "vibration_features.h"

#include <math.h>

namespace
{
constexpr uint32_t VIBRATION_WINDOW_MS = 200;

float sumSquares = 0.0f;
float peakG = 0.0f;
uint32_t sampleCount = 0;
uint32_t windowStartedAtMs = 0;
}

namespace VibrationFeatures
{
void reset(uint32_t startedAtMs)
{
    sumSquares = 0.0f;
    peakG = 0.0f;
    sampleCount = 0;
    windowStartedAtMs = startedAtMs;
}

float calculateAmplitudeG(const AccelerationSample &sample)
{
    return sqrtf(sample.xG * sample.xG +
                 sample.yG * sample.yG +
                 sample.zG * sample.zG);
}

bool addSample(const AccelerationSample &sample,
               uint32_t sampleTimeMs,
               VibrationFeatureResult &result)
{
    const float amplitudeG = calculateAmplitudeG(sample);

    sumSquares += amplitudeG * amplitudeG;
    if (amplitudeG > peakG)
    {
        peakG = amplitudeG;
    }
    ++sampleCount;

    if (sampleTimeMs - windowStartedAtMs < VIBRATION_WINDOW_MS)
    {
        return false;
    }

    result.rmsAmplitudeG = sqrtf(sumSquares / static_cast<float>(sampleCount));
    result.peakAmplitudeG = peakG;
    result.sampleTimeMs = sampleTimeMs;

    reset(sampleTimeMs);
    return true;
}
} // namespace VibrationFeatures
