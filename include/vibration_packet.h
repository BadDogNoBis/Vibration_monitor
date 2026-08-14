#pragma once

#include <stdint.h>

struct VibrationPacket
{
    uint32_t sequence;
    uint32_t terminalUptimeMs;
    float rmsAmplitudeG;
    float peakAmplitudeG;
};
