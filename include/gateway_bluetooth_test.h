#pragma once

#include "temperature_packet.h"
#include "vibration_packet.h"

namespace GatewayBluetoothTest
{
void begin();
void recordTemperature(const TemperaturePacket &packet);
void recordVibration(const VibrationPacket &packet);
} // namespace GatewayBluetoothTest
