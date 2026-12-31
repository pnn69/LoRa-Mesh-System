
#include "TimeManager.h"

#include <time.h>

// -----------------------------------------------------------------------------
// Amsterdam timezone configuration.
//
// CET-1: Central European Time, UTC+1.
// CEST:  Central European Summer Time, UTC+2.
//
// The rules automatically switch on the last Sunday of March and October.
// -----------------------------------------------------------------------------

static constexpr char AMSTERDAM_TIMEZONE[] =
    "CET-1CEST,M3.5.0/2,M10.5.0/3";

// NTP servers used to synchronise the bridge clock.
static constexpr char NTP_SERVER_1[] = "nl.pool.ntp.org";
static constexpr char NTP_SERVER_2[] = "pool.ntp.org";


// -----------------------------------------------------------------------------
// Starts timezone configuration and NTP synchronisation.
//
// configTzTime() configures the local timezone and starts the ESP32 SNTP
// service. The clock will become valid when an NTP response is received.
// -----------------------------------------------------------------------------

void TimeManager::begin()
{
    Serial.println();
    Serial.println("[TIME] Configuring Amsterdam local time");

    configTzTime(
        AMSTERDAM_TIMEZONE,
        NTP_SERVER_1,
        NTP_SERVER_2
    );

    Serial.println("[TIME] NTP synchronisation requested");
    Serial.print("[TIME] Primary server: ");
    Serial.println(NTP_SERVER_1);
}


// -----------------------------------------------------------------------------
// Checks whether the system clock has been synchronised.
//
// The timestamp threshold prevents an unsynchronised clock, which normally
// starts near the Unix epoch, from being displayed as a real date.
// -----------------------------------------------------------------------------

bool TimeManager::isTimeSynced() const
{
    time_t now = time(nullptr);

    // 1 January 2024 is used as a conservative validity threshold.
    return now >= 1704067200;
}
