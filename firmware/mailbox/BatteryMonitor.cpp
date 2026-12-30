#include "BatteryMonitor.h"

void BatteryMonitor::begin(
    int adcPin,
    float adcReferenceMv,
    float dividerRatio,
    uint8_t sampleCount
)
{
    pin = adcPin;
    referenceMv = adcReferenceMv;
    dividerRatio = dividerRatio;
    samples = sampleCount > 0 ? sampleCount : 1;

    pinMode(pin, INPUT);
}

uint32_t BatteryMonitor::readMillivolts()
{
    uint32_t sum = 0;

    for (uint8_t i = 0; i < samples; i++)
    {
        sum += analogRead(pin);
        delay(2);
    }

    const float average = static_cast<float>(sum) / samples;
    const float adcMaximum = 4095.0f;
    const float batteryMv =
        (average * referenceMv / adcMaximum) * dividerRatio;

    return static_cast<uint32_t>(batteryMv + 0.5f);
}
