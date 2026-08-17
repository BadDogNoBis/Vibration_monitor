#include "terminal_e22_to_gateway.h"

#include <Arduino.h>

#include "pins.h"

namespace
{
constexpr uint32_t E22_UART_BAUD = 9600;
constexpr size_t MESSAGE_BUFFER_SIZE = 64;

bool initialized = false;

void setNormalTransmissionMode()
{
    if (E22_M0_PIN >= 0)
    {
        pinMode(E22_M0_PIN, OUTPUT);
        digitalWrite(E22_M0_PIN, LOW);
    }

    if (E22_M1_PIN >= 0)
    {
        pinMode(E22_M1_PIN, OUTPUT);
        digitalWrite(E22_M1_PIN, LOW);
    }
}

bool e22IsIdle()
{
    return E22_AUX_PIN < 0 || digitalRead(E22_AUX_PIN) == HIGH;
}
} // namespace

namespace TerminalE22ToGateway
{
void begin()
{
    if (E22_UART_RX_PIN < 0 || E22_UART_TX_PIN < 0)
    {
        Serial.println("E22-400T22D disabled: set UART RX/TX pins in pins.h.");
        return;
    }

    setNormalTransmissionMode();

    if (E22_AUX_PIN >= 0)
    {
        pinMode(E22_AUX_PIN, INPUT);
    }

    Serial2.begin(E22_UART_BAUD,
                  SERIAL_8N1,
                  E22_UART_RX_PIN,
                  E22_UART_TX_PIN);

    delay(100);
    initialized = true;
    Serial.println("E22-400T22D LoRa link initialized in transparent mode.");
}

bool isReady()
{
    return initialized && e22IsIdle();
}

bool sendTemperature(uint32_t sequence,
                     uint32_t sampleTimeMs,
                     float temperatureC)
{
    if (!isReady())
    {
        return false;
    }

    char message[MESSAGE_BUFFER_SIZE];
    const int messageLength = snprintf(
        message,
        sizeof(message),
        "TEMP,%lu,%lu,%.4f\r\n",
        static_cast<unsigned long>(sequence),
        static_cast<unsigned long>(sampleTimeMs),
        temperatureC);

    if (messageLength <= 0 ||
        static_cast<size_t>(messageLength) >= sizeof(message))
    {
        Serial.println("E22 message formatting failed.");
        return false;
    }

    const size_t bytesWritten = Serial2.write(
        reinterpret_cast<const uint8_t *>(message),
        static_cast<size_t>(messageLength));

    if (bytesWritten != static_cast<size_t>(messageLength))
    {
        Serial.println("E22 UART transmission failed.");
        return false;
    }

    Serial.print("E22 LoRa TX: ");
    Serial.print(message);
    return true;
}

bool sendVibration(uint32_t sequence,
                   uint32_t sampleTimeMs,
                   float rmsAmplitudeG,
                   float peakAmplitudeG)
{
    if (!isReady())
    {
        return false;
    }

    char message[MESSAGE_BUFFER_SIZE];
    const int messageLength = snprintf(
        message,
        sizeof(message),
        "VIB,%lu,%lu,%.4f,%.4f\r\n",
        static_cast<unsigned long>(sequence),
        static_cast<unsigned long>(sampleTimeMs),
        rmsAmplitudeG,
        peakAmplitudeG);

    if (messageLength <= 0 ||
        static_cast<size_t>(messageLength) >= sizeof(message))
    {
        Serial.println("E22 vibration message formatting failed.");
        return false;
    }

    const size_t bytesWritten = Serial2.write(
        reinterpret_cast<const uint8_t *>(message),
        static_cast<size_t>(messageLength));

    if (bytesWritten != static_cast<size_t>(messageLength))
    {
        Serial.println("E22 vibration UART transmission failed.");
        return false;
    }

    Serial.print("E22 LoRa TX: ");
    Serial.print(message);
    return true;
}
} // namespace TerminalE22ToGateway 
