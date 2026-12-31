
#pragma once

#include <Arduino.h>

// -----------------------------------------------------------------------------
// TimeManager
//
// Starts network time synchronisation using NTP and configures the ESP32
// local timezone for Amsterdam.
//
// The ESP32 automatically applies CET/CEST daylight-saving rules.
// -----------------------------------------------------------------------------

class TimeManager
{
public:

    // Configure the timezone and start NTP synchronisation.
    // This can be called even if Wi-Fi is temporarily unavailable.
    void begin();

    // Returns true once the system clock has a plausible synchronised time.
    bool isTimeSynced() const;
};
