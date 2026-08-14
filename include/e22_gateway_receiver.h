#pragma once

#include "temperature_packet.h"
#include "vibration_packet.h"

namespace E22GatewayReceiver
{
void begin();
void update();
bool takeLatestPacket(TemperaturePacket &packet);
bool takeLatestVibrationPacket(VibrationPacket &packet);
uint32_t validTemperaturePacketCount();
uint32_t validVibrationPacketCount();
uint32_t malformedPacketCount();
bool auxIsReady();
} // namespace E22GatewayReceiver
