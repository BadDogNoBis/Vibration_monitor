#include "e22_gateway_receiver.h"

#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "gateway_pins.h"

namespace
{
constexpr uint32_t E22_UART_BAUD = 9600;
constexpr uint32_t E22_STARTUP_TIMEOUT_MS = 3000;
constexpr size_t LINE_BUFFER_SIZE = 80;

char lineBuffer[LINE_BUFFER_SIZE];
size_t lineLength = 0;
bool lineOverflowed = false;

TemperaturePacket latestPacket{};
bool packetAvailable = false;
VibrationPacket latestVibrationPacket{};
bool vibrationPacketAvailable = false;
uint32_t temperaturePacketCount = 0;
uint32_t vibrationPacketCount = 0;
uint32_t invalidPacketCount = 0;

bool waitForE22Ready()
{
    const uint32_t startedAtMs = millis();

    while (digitalRead(GATEWAY_E22_AUX_PIN) == LOW)
    {
        if (millis() - startedAtMs >= E22_STARTUP_TIMEOUT_MS)
        {
            return false;
        }

        delay(1);
    }

    return true;
}

bool parseTemperaturePacket(const char *line, TemperaturePacket &packet)
{
    char messageType[8] = {};
    unsigned long sequence = 0;
    unsigned long terminalUptimeMs = 0;
    float temperatureC = 0.0f;
    char trailingCharacter = '\0';

    const int fieldsParsed = sscanf(
        line,
        "%7[^,],%lu,%lu,%f%c",
        messageType,
        &sequence,
        &terminalUptimeMs,
        &temperatureC,
        &trailingCharacter);

    if (fieldsParsed != 4 || strcmp(messageType, "TEMP") != 0)
    {
        return false;
    }

    if (!isfinite(temperatureC) || temperatureC < -55.0f || temperatureC > 125.0f)
    {
        return false;
    }

    packet.sequence = static_cast<uint32_t>(sequence);
    packet.terminalUptimeMs = static_cast<uint32_t>(terminalUptimeMs);
    packet.temperatureC = temperatureC;
    return true;
}

bool parseVibrationPacket(const char *line, VibrationPacket &packet)
{
    char messageType[8] = {};
    unsigned long sequence = 0;
    unsigned long terminalUptimeMs = 0;
    float rmsAmplitudeG = 0.0f;
    float peakAmplitudeG = 0.0f;
    char trailingCharacter = '\0';

    const int fieldsParsed = sscanf(
        line,
        "%7[^,],%lu,%lu,%f,%f%c",
        messageType,
        &sequence,
        &terminalUptimeMs,
        &rmsAmplitudeG,
        &peakAmplitudeG,
        &trailingCharacter);

    if (fieldsParsed != 5 || strcmp(messageType, "VIB") != 0)
    {
        return false;
    }

    if (!isfinite(rmsAmplitudeG) || !isfinite(peakAmplitudeG) ||
        rmsAmplitudeG < 0.0f || peakAmplitudeG < 0.0f ||
        rmsAmplitudeG > 4.0f || peakAmplitudeG > 4.0f)
    {
        return false;
    }

    packet.sequence = static_cast<uint32_t>(sequence);
    packet.terminalUptimeMs = static_cast<uint32_t>(terminalUptimeMs);
    packet.rmsAmplitudeG = rmsAmplitudeG;
    packet.peakAmplitudeG = peakAmplitudeG;
    return true;
}

void processCompletedLine()
{
    lineBuffer[lineLength] = '\0';

    if (lineOverflowed)
    {
        Serial.println("E22 RX error: line exceeded receive buffer.");
    }
    else if (lineLength > 0)
    {
        Serial.print("[LORA RX RAW] ");
        Serial.println(lineBuffer);

        TemperaturePacket parsedPacket{};
        if (parseTemperaturePacket(lineBuffer, parsedPacket))
        {
            latestPacket = parsedPacket;
            packetAvailable = true;
            ++temperaturePacketCount;
        }
        else
        {
            VibrationPacket parsedVibrationPacket{};
            if (parseVibrationPacket(lineBuffer, parsedVibrationPacket))
            {
                latestVibrationPacket = parsedVibrationPacket;
                vibrationPacketAvailable = true;
                ++vibrationPacketCount;
            }
            else
            {
                ++invalidPacketCount;
                Serial.print("E22 RX rejected malformed packet: ");
                Serial.println(lineBuffer);
            }
        }
    }

    lineLength = 0;
    lineOverflowed = false;
}
} // namespace

namespace E22GatewayReceiver
{
void begin()
{
    pinMode(GATEWAY_E22_AUX_PIN, INPUT);

    Serial2.begin(E22_UART_BAUD,
                  SERIAL_8N1,
                  GATEWAY_E22_UART_RX_PIN,
                  GATEWAY_E22_UART_TX_PIN);

    lineLength = 0;
    lineOverflowed = false;
    packetAvailable = false;
    vibrationPacketAvailable = false;
    temperaturePacketCount = 0;
    vibrationPacketCount = 0;
    invalidPacketCount = 0;

    Serial.println("Gateway E22 UART initialized: RXD2=GPIO5, TXD2=GPIO17, 9600 8-N-1.");
    Serial.println("Gateway E22 AUX input: GPIO35.");

    if (waitForE22Ready())
    {
        Serial.println("Gateway E22 AUX is HIGH: module is ready.");
    }
    else
    {
        Serial.println("Gateway E22 AUX warning: stayed LOW for 3 seconds; receiver will continue.");
    }
}

void update()
{
    while (Serial2.available() > 0)
    {
        const char received = static_cast<char>(Serial2.read());

        if (received == '\r')
        {
            continue;
        }

        if (received == '\n')
        {
            processCompletedLine();
            continue;
        }

        if (lineLength + 1 < sizeof(lineBuffer))
        {
            lineBuffer[lineLength++] = received;
        }
        else
        {
            lineOverflowed = true;
        }
    }
}

bool takeLatestPacket(TemperaturePacket &packet)
{
    if (!packetAvailable)
    {
        return false;
    }

    packet = latestPacket;
    packetAvailable = false;
    return true;
}

bool takeLatestVibrationPacket(VibrationPacket &packet)
{
    if (!vibrationPacketAvailable)
    {
        return false;
    }

    packet = latestVibrationPacket;
    vibrationPacketAvailable = false;
    return true;
}

uint32_t validTemperaturePacketCount()
{
    return temperaturePacketCount;
}

uint32_t validVibrationPacketCount()
{
    return vibrationPacketCount;
}

uint32_t malformedPacketCount()
{
    return invalidPacketCount;
}

bool auxIsReady()
{
    return digitalRead(GATEWAY_E22_AUX_PIN) == HIGH;
}
} // namespace E22GatewayReceiver
