#pragma once

#include <stdint.h>

namespace TerminalE22ToGateway
{
void begin();
bool isReady();
bool sendTemperature(uint32_t sequence,
                     uint32_t sampleTimeMs,
                     float temperatureC);
bool sendVibration(uint32_t sequence,
                   uint32_t sampleTimeMs,
                   float rmsAmplitudeG,
                   float peakAmplitudeG);
} // namespace TerminalE22ToGateway
