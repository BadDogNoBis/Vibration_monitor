#pragma once

#include <stdint.h>

namespace TemperatureSensor
{
void begin();
void update();
bool takeLatestReading(float &temperatureC, uint32_t &sampleTimeMs);
} // namespace TemperatureSensor
