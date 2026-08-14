#include "temperature_sensor.h"

#include <Arduino.h>
#include <DallasTemperature.h>
#include <OneWire.h>

#include "pins.h"

namespace
{
constexpr uint32_t READ_INTERVAL_MS = 1000;

OneWire oneWire;
DallasTemperature sensors(&oneWire);

bool initialized = false;
uint32_t conversionRequestedAtMs = 0;
float latestTemperatureC = 0.0f;
uint32_t latestSampleTimeMs = 0;
bool newReadingAvailable = false;
} // namespace

namespace TemperatureSensor
{
void begin()
{
    if (DS18B20_DQ_PIN < 0)
    {
        Serial.println("Temperature sensor disabled: set DS18B20_DQ_PIN in pins.h.");
        return;
    }

    oneWire.begin(DS18B20_DQ_PIN);
    sensors.begin();

    // Start conversions asynchronously so other sensor modules can keep running.
    sensors.setWaitForConversion(false);
    sensors.requestTemperatures();
    conversionRequestedAtMs = millis();
    initialized = true;

    Serial.println("DS18B20 module initialized.");
}

void update()
{
    if (!initialized)
    {
        return;
    }

    const uint32_t nowMs = millis();
    if (nowMs - conversionRequestedAtMs < READ_INTERVAL_MS)
    {
        return;
    }

    const float temperatureC = sensors.getTempCByIndex(0);

    if (temperatureC == DEVICE_DISCONNECTED_C)
    {
        Serial.println("DS18B20 not found. Check wiring and pull-up resistor.");
    }
    else
    {
        latestTemperatureC = temperatureC;
        latestSampleTimeMs = nowMs;
        newReadingAvailable = true;

        Serial.print(">temperature_c:");
        Serial.println(temperatureC, 4);
    }

    sensors.requestTemperatures();
    conversionRequestedAtMs = nowMs;
}

bool takeLatestReading(float &temperatureC, uint32_t &sampleTimeMs)
{
    if (!newReadingAvailable)
    {
        return false;
    }

    temperatureC = latestTemperatureC;
    sampleTimeMs = latestSampleTimeMs;
    newReadingAvailable = false;
    return true;
}
} // namespace TemperatureSensor
