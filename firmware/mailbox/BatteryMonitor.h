#pragma once

#include <Arduino.h>

class BatteryMonitor
{
public:
    void begin(
        int adcPin,
        float adcReferenceMv,
        float dividerRatio,
        uint8_t sampleCount = 8
    );

    uint32_t readMillivolts();

private:
    int pin = 0;
    float referenceMv = 3300.0f;
    float dividerRatio = 2.0f;
    uint8_t samples = 8;
};
