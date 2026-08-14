#pragma once

#include <stdint.h>

struct TemperaturePacket
{
    uint32_t sequence;
    uint32_t terminalUptimeMs;
    float temperatureC;
};
