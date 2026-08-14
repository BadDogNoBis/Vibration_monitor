#include "temperature_to_terminal_e22.h"

#include <Arduino.h>

#include "temperature_sensor.h"
#include "terminal_e22_to_gateway.h"

namespace
{
uint32_t messageSequence = 0;
uint32_t pendingSequence = 0;
uint32_t pendingSampleTimeMs = 0;
float pendingTemperatureC = 0.0f;
bool messagePending = false;
} // namespace

namespace TemperatureToTerminalE22
{
void begin()
{
    messageSequence = 0;
    messagePending = false;
}

void update()
{
    if (!messagePending)
    {
        if (!TemperatureSensor::takeLatestReading(
                pendingTemperatureC, pendingSampleTimeMs))
        {
            return;
        }

        pendingSequence = ++messageSequence;
        messagePending = true;
    }

    if (TerminalE22ToGateway::sendTemperature(
            pendingSequence, pendingSampleTimeMs, pendingTemperatureC))
    {
        messagePending = false;
    }
}
} // namespace TemperatureToTerminalE22
