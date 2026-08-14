#include "vibration_to_terminal_e22.h"

#include <Arduino.h>

#include "accelerometer.h"
#include "terminal_e22_to_gateway.h"

namespace
{
uint32_t messageSequence = 0;
uint32_t pendingSequence = 0;
uint32_t pendingSampleTimeMs = 0;
float pendingRmsAmplitudeG = 0.0f;
float pendingPeakAmplitudeG = 0.0f;
bool messagePending = false;
} // namespace

namespace VibrationToTerminalE22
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
        if (!Accelerometer::takeLatestVibration(
                pendingRmsAmplitudeG,
                pendingPeakAmplitudeG,
                pendingSampleTimeMs))
        {
            return;
        }

        pendingSequence = ++messageSequence;
        messagePending = true;
    }

    if (TerminalE22ToGateway::sendVibration(
            pendingSequence,
            pendingSampleTimeMs,
            pendingRmsAmplitudeG,
            pendingPeakAmplitudeG))
    {
        messagePending = false;
    }
}
} // namespace VibrationToTerminalE22
