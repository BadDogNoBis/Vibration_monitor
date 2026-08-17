#include "gateway_bluetooth_test.h"

#include <Arduino.h>
#include <BluetoothSerial.h>
#include <stdio.h>

#if !defined(CONFIG_BT_ENABLED) || !defined(CONFIG_BLUEDROID_ENABLED)
#error "Bluetooth is not enabled for this ESP32 build."
#endif

#if !defined(CONFIG_BT_SPP_ENABLED)
#error "Classic Bluetooth SPP is not available for this target."
#endif

namespace
{
constexpr char BLUETOOTH_DEVICE_NAME[] = "WT32-E22-Gateway";
constexpr size_t BLUETOOTH_LINE_BUFFER_SIZE = 96;

BluetoothSerial bluetoothSerial;
bool bluetoothStarted = false;

void sendLine(const char *line, int lineLength)
{
    if (!bluetoothStarted || !bluetoothSerial.hasClient())
    {
        return;
    }

    if (lineLength <= 0 ||
        static_cast<size_t>(lineLength) >= BLUETOOTH_LINE_BUFFER_SIZE)
    {
        Serial.println("Bluetooth test error: output line formatting failed.");
        return;
    }

    const size_t bytesWritten = bluetoothSerial.write(
        reinterpret_cast<const uint8_t *>(line),
        static_cast<size_t>(lineLength));
    if (bytesWritten != static_cast<size_t>(lineLength))
    {
        Serial.println("Bluetooth test warning: output line was not fully sent.");
    }
}
} // namespace

namespace GatewayBluetoothTest
{
void begin()
{
    bluetoothStarted = bluetoothSerial.begin(BLUETOOTH_DEVICE_NAME);
    if (bluetoothStarted)
    {
        Serial.printf(
            "Bluetooth SPP test ready: pair the PC with %s.\n",
            BLUETOOTH_DEVICE_NAME);
        Serial.println("Bluetooth CSV: TEMP,sequence,terminal_ms,temperature_c");
        Serial.println("Bluetooth CSV: VIB,sequence,terminal_ms,rms_g,peak_g");
    }
    else
    {
        Serial.println("Bluetooth SPP test failed to start.");
    }
}

void recordTemperature(const TemperaturePacket &packet)
{
    char line[BLUETOOTH_LINE_BUFFER_SIZE] = {};
    int lineLength = snprintf(
        line,
        sizeof(line),
        "TEMP,%lu,%lu,%.4f\r\n",
        static_cast<unsigned long>(packet.sequence),
        static_cast<unsigned long>(packet.terminalUptimeMs),
        packet.temperatureC);
    sendLine(line, lineLength);

    lineLength = snprintf(
        line,
        sizeof(line),
        ">gateway_temperature_c:%.4f\n",
        packet.temperatureC);
    sendLine(line, lineLength);
}

void recordVibration(const VibrationPacket &packet)
{
    char line[BLUETOOTH_LINE_BUFFER_SIZE] = {};
    int lineLength = snprintf(
        line,
        sizeof(line),
        "VIB,%lu,%lu,%.4f,%.4f\r\n",
        static_cast<unsigned long>(packet.sequence),
        static_cast<unsigned long>(packet.terminalUptimeMs),
        packet.rmsAmplitudeG,
        packet.peakAmplitudeG);
    sendLine(line, lineLength);

    lineLength = snprintf(
        line,
        sizeof(line),
        ">gateway_vibration_rms_g:%.4f\n",
        packet.rmsAmplitudeG);
    sendLine(line, lineLength);

    lineLength = snprintf(
        line,
        sizeof(line),
        ">gateway_vibration_peak_g:%.4f\n",
        packet.peakAmplitudeG);
    sendLine(line, lineLength);
}
} // namespace GatewayBluetoothTest
