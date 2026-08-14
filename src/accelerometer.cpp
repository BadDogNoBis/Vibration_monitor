#include "accelerometer.h"

#include <Arduino.h>
#include <Wire.h>
#include <math.h>

#include "pins.h"

namespace
{
constexpr uint8_t LIS3DH_ADDRESS_SA0_LOW = 0x18;
constexpr uint8_t LIS3DH_ADDRESS_SA0_HIGH = 0x19;
constexpr uint32_t I2C_FREQUENCY = 400000;
constexpr uint32_t SAMPLE_RATE_HZ = 400;
constexpr uint32_t SAMPLE_INTERVAL_US = 1000000UL / SAMPLE_RATE_HZ;
constexpr uint32_t PRINT_INTERVAL_MS = 100;
constexpr uint32_t VIBRATION_WINDOW_MS = 200;

namespace Lis3dhRegister
{
constexpr uint8_t WHO_AM_I = 0x0F;
constexpr uint8_t CTRL_REG1 = 0x20;
constexpr uint8_t CTRL_REG2 = 0x21;
constexpr uint8_t CTRL_REG4 = 0x23;
constexpr uint8_t STATUS_REG = 0x27;
constexpr uint8_t OUT_X_L = 0x28;
} // namespace Lis3dhRegister

bool initialized = false;
uint32_t nextSampleUs = 0;
uint32_t lastPrintMs = 0;
uint8_t lis3dhAddress = LIS3DH_ADDRESS_SA0_LOW;

float vibrationSumSquares = 0.0f;
float vibrationPeakG = 0.0f;
uint32_t vibrationSampleCount = 0;
uint32_t vibrationWindowStartedAtMs = 0;
float latestVibrationRmsG = 0.0f;
float latestVibrationPeakG = 0.0f;
uint32_t latestVibrationTimeMs = 0;
bool vibrationAvailable = false;

bool writeRegister(uint8_t reg, uint8_t value)
{
    Wire.beginTransmission(lis3dhAddress);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool readRegister(uint8_t reg, uint8_t &value)
{
    Wire.beginTransmission(lis3dhAddress);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0)
    {
        return false;
    }

    if (Wire.requestFrom(lis3dhAddress, static_cast<uint8_t>(1)) != 1)
    {
        return false;
    }

    value = Wire.read();
    return true;
}

bool findLis3dh()
{
    constexpr uint8_t addresses[] = {
        LIS3DH_ADDRESS_SA0_LOW,
        LIS3DH_ADDRESS_SA0_HIGH,
    };

    for (const uint8_t address : addresses)
    {
        lis3dhAddress = address;

        uint8_t deviceId = 0;
        if (readRegister(Lis3dhRegister::WHO_AM_I, deviceId) && deviceId == 0x33)
        {
            return true;
        }
    }

    return false;
}

bool initializeLis3dh()
{
    if (!findLis3dh())
    {
        Serial.println("LIS3DH not found at I2C address 0x18 or 0x19. Check SDA/SCL and power.");
        return false;
    }

    // 400 Hz ODR, normal mode, all three axes enabled.
    if (!writeRegister(Lis3dhRegister::CTRL_REG1, 0b01110111))
    {
        return false;
    }

    // Route high-pass filtered data to the output registers (FDS=1, CTRL_REG2).
    // The per-axis HPF removes the DC/gravity component on every axis regardless of
    // mounting orientation; cutoff is ODR/50 ~ 8 Hz at 400 Hz ODR (HPCF=00).
    if (!writeRegister(Lis3dhRegister::CTRL_REG2, 0b00001000))
    {
        return false;
    }

    // Block-data update, +/-2 g range, high-resolution mode.
    if (!writeRegister(Lis3dhRegister::CTRL_REG4, 0b10001000))
    {
        return false;
    }

    delay(10);
    return true;
}

bool readAcceleration(float &xG, float &yG, float &zG)
{
    uint8_t status = 0;
    if (!readRegister(Lis3dhRegister::STATUS_REG, status) || (status & 0x08) == 0)
    {
        return false;
    }

    Wire.beginTransmission(lis3dhAddress);
    Wire.write(Lis3dhRegister::OUT_X_L | 0x80);
    if (Wire.endTransmission(false) != 0 ||
        Wire.requestFrom(lis3dhAddress, static_cast<uint8_t>(6)) != 6)
    {
        return false;
    }

    const int16_t xRaw = static_cast<int16_t>(Wire.read() | (Wire.read() << 8)) >> 4;
    const int16_t yRaw = static_cast<int16_t>(Wire.read() | (Wire.read() << 8)) >> 4;
    const int16_t zRaw = static_cast<int16_t>(Wire.read() | (Wire.read() << 8)) >> 4;

    xG = xRaw * 0.001f;
    yG = yRaw * 0.001f;
    zG = zRaw * 0.001f;
    return true;
}
} // namespace

namespace Accelerometer
{
void begin()
{
    if (LIS3DH_SDA_PIN < 0 || LIS3DH_SCL_PIN < 0)
    {
        Serial.println("LIS3DH module disabled: set SDA/SCL pins in pins.h.");
        return;
    }

    Wire.begin(LIS3DH_SDA_PIN, LIS3DH_SCL_PIN, I2C_FREQUENCY);
    if (!initializeLis3dh())
    {
        Serial.println("LIS3DH initialization failed.");
        return;
    }

    initialized = true;
    nextSampleUs = micros();
    lastPrintMs = millis();
    vibrationWindowStartedAtMs = lastPrintMs;
    vibrationSumSquares = 0.0f;
    vibrationPeakG = 0.0f;
    vibrationSampleCount = 0;
    vibrationAvailable = false;

    Serial.printf(
        "LIS3DH initialized: address=0x%02X, SDA=GPIO%d, SCL=GPIO%d, sample=%lu Hz.\n",
        lis3dhAddress,
        LIS3DH_SDA_PIN,
        LIS3DH_SCL_PIN,
        static_cast<unsigned long>(SAMPLE_RATE_HZ));
    Serial.println("LIS3DH Teleplot variables: accel_x_g, accel_y_g, accel_z_g, accel_magnitude_g.");
}

void update()
{
    if (!initialized)
    {
        return;
    }

    const uint32_t nowUs = micros();
    if (static_cast<int32_t>(nowUs - nextSampleUs) < 0)
    {
        return;
    }
    nextSampleUs += SAMPLE_INTERVAL_US;

    float xG = 0.0f;
    float yG = 0.0f;
    float zG = 0.0f;
    if (!readAcceleration(xG, yG, zG))
    {
        return;
    }

    const uint32_t nowMs = millis();
    const float amplitudeG = sqrtf(xG * xG + yG * yG + zG * zG);

    vibrationSumSquares += amplitudeG * amplitudeG;
    if (amplitudeG > vibrationPeakG)
    {
        vibrationPeakG = amplitudeG;
    }
    ++vibrationSampleCount;

    if (nowMs - vibrationWindowStartedAtMs >= VIBRATION_WINDOW_MS &&
        vibrationSampleCount > 0)
    {
        latestVibrationRmsG = sqrtf(
            vibrationSumSquares / static_cast<float>(vibrationSampleCount));
        latestVibrationPeakG = vibrationPeakG;
        latestVibrationTimeMs = nowMs;
        vibrationAvailable = true;

        Serial.printf(">vibration_rms_g:%.4f\n", latestVibrationRmsG);
        Serial.printf(">vibration_peak_g:%.4f\n", latestVibrationPeakG);

        vibrationWindowStartedAtMs = nowMs;
        vibrationSumSquares = 0.0f;
        vibrationPeakG = 0.0f;
        vibrationSampleCount = 0;
    }

    if (nowMs - lastPrintMs < PRINT_INTERVAL_MS)
    {
        return;
    }

    lastPrintMs = nowMs;

    Serial.printf(">accel_x_g:%.4f\n", xG);
    Serial.printf(">accel_y_g:%.4f\n", yG);
    Serial.printf(">accel_z_g:%.4f\n", zG);
    Serial.printf(">accel_magnitude_g:%.4f\n", amplitudeG);
}

bool takeLatestVibration(float &rmsAmplitudeG,
                         float &peakAmplitudeG,
                         uint32_t &sampleTimeMs)
{
    if (!vibrationAvailable)
    {
        return false;
    }

    rmsAmplitudeG = latestVibrationRmsG;
    peakAmplitudeG = latestVibrationPeakG;
    sampleTimeMs = latestVibrationTimeMs;
    vibrationAvailable = false;
    return true;
}
} // namespace Accelerometer
