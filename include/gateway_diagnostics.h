#pragma once

#include "temperature_packet.h"
#include "vibration_packet.h"

namespace GatewayDiagnostics
{
void begin();
void update();
void recordTemperature(const TemperaturePacket &packet);
void recordVibration(const VibrationPacket &packet);
} // namespace GatewayDiagnostics
