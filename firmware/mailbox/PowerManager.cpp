#include "PowerManager.h"

void PowerManager::begin()
{
    initialised = true;
}

void PowerManager::enterSleep(uint32_t durationMs)
{
    if (!initialised)
    {
        begin();
    }

    delay(durationMs);
}

void PowerManager::wake()
{
    initialised = true;
}
