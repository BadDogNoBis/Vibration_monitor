#include <Arduino.h>

#if defined(DEVICE_ROLE_TERMINAL)

#include "accelerometer.h"
#include "temperature_sensor.h"
#include "temperature_to_terminal_e22.h"
#include "terminal_e22_to_gateway.h"
#include "vibration_to_terminal_e22.h"

#elif defined(DEVICE_ROLE_GATEWAY)

#include "e22_gateway_receiver.h"
#include "gateway_diagnostics.h"
#include "temperature_packet.h"
#include "vibration_packet.h"

#if defined(GATEWAY_BLUETOOTH_TEST)
#include "gateway_bluetooth_test.h"
#endif

#else
#error "Select a PlatformIO environment with a DEVICE_ROLE build flag."
#endif

namespace
{
constexpr uint32_t DEBUG_SERIAL_BAUD = 115200;
}

void setup()
{
    Serial.begin(DEBUG_SERIAL_BAUD);
    delay(500);

#if defined(DEVICE_ROLE_TERMINAL)
    Serial.println("Terminal sensor node starting...");

    TemperatureSensor::begin();
    Accelerometer::begin();
    TerminalE22ToGateway::begin();
    TemperatureToTerminalE22::begin();
    VibrationToTerminalE22::begin();
#elif defined(DEVICE_ROLE_GATEWAY)
    Serial.println("WT32-ETH01 gateway starting...");

    E22GatewayReceiver::begin();
    GatewayDiagnostics::begin();
#if defined(GATEWAY_BLUETOOTH_TEST)
    GatewayBluetoothTest::begin();
#endif
#endif
}

void loop()
{
#if defined(DEVICE_ROLE_TERMINAL)
    TemperatureSensor::update();
    Accelerometer::update();
    TemperatureToTerminalE22::update();
    VibrationToTerminalE22::update();
#elif defined(DEVICE_ROLE_GATEWAY)
    E22GatewayReceiver::update();
    GatewayDiagnostics::update();

    TemperaturePacket packet{};
    if (E22GatewayReceiver::takeLatestPacket(packet))
    {
        GatewayDiagnostics::recordTemperature(packet);
#if defined(GATEWAY_BLUETOOTH_TEST)
        GatewayBluetoothTest::recordTemperature(packet);
#endif
    }

    VibrationPacket vibrationPacket{};
    if (E22GatewayReceiver::takeLatestVibrationPacket(vibrationPacket))
    {
        GatewayDiagnostics::recordVibration(vibrationPacket);
#if defined(GATEWAY_BLUETOOTH_TEST)
        GatewayBluetoothTest::recordVibration(vibrationPacket);
#endif
    }
#endif
}
