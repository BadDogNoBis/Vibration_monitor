#include "gateway_diagnostics.h"

#include <Arduino.h>

#include "e22_gateway_receiver.h"

namespace
{
constexpr uint32_t SUMMARY_INTERVAL_MS = 5000;
uint32_t lastSummaryAtMs = 0;
}

namespace GatewayDiagnostics
{
void begin()
{
    lastSummaryAtMs = millis();
    Serial.println("Gateway diagnostics mode: COM4 LoRa receiver output.");
    Serial.println("HTTP port 80 diagnostics disabled.");
    Serial.println("Raw frames use [LORA RX RAW]; parsed values use Teleplot format.");
}

void update()
{
    const uint32_t nowMs = millis();
    if (nowMs - lastSummaryAtMs < SUMMARY_INTERVAL_MS)
    {
        return;
    }

    lastSummaryAtMs = nowMs;
    Serial.printf(
        "[LORA RX SUMMARY] TEMP=%lu, VIB=%lu, MALFORMED=%lu, AUX=%s\n",
        static_cast<unsigned long>(E22GatewayReceiver::validTemperaturePacketCount()),
        static_cast<unsigned long>(E22GatewayReceiver::validVibrationPacketCount()),
        static_cast<unsigned long>(E22GatewayReceiver::malformedPacketCount()),
        E22GatewayReceiver::auxIsReady() ? "HIGH/READY" : "LOW/BUSY");
}

void recordTemperature(const TemperaturePacket &packet)
{
    Serial.printf(
        "[LORA RX OK] TEMP sequence=%lu, terminal_ms=%lu, temperature=%.4f C\n",
        static_cast<unsigned long>(packet.sequence),
        static_cast<unsigned long>(packet.terminalUptimeMs),
        packet.temperatureC);
    Serial.printf(">gateway_temperature_c:%.4f\n", packet.temperatureC);
}

void recordVibration(const VibrationPacket &packet)
{
    Serial.printf(
        "[LORA RX OK] VIB sequence=%lu, terminal_ms=%lu, rms=%.4f g, peak=%.4f g\n",
        static_cast<unsigned long>(packet.sequence),
        static_cast<unsigned long>(packet.terminalUptimeMs),
        packet.rmsAmplitudeG,
        packet.peakAmplitudeG);
    Serial.printf(">gateway_vibration_rms_g:%.4f\n", packet.rmsAmplitudeG);
    Serial.printf(">gateway_vibration_peak_g:%.4f\n", packet.peakAmplitudeG);
}
} // namespace GatewayDiagnostics
