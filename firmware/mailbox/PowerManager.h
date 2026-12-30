#pragma once

#include <Arduino.h>

class PowerManager
{
public:
    void begin();
    void enterSleep(uint32_t durationMs);
    void wake();

private:
    bool initialised = false;
};
