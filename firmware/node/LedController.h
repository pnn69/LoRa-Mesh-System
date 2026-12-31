
#pragma once

#include <Arduino.h>

static constexpr uint8_t LED_EVENT_QUEUE_SIZE = 8;

enum class LedEvent : uint8_t
{
    RX_OTHER,
    RX_LOCAL,
    TX_SUCCESS
};

struct LedPatternStep
{
    bool ledOn;
    uint16_t durationMs;
};

class LedController
{
public:
    void begin(uint32_t pin, bool activeHigh);
    void update();

    void receivedOther();
    void receivedLocal();
    void transmitted();

private:
    uint32_t ledPin = 0;
    bool ledActiveHigh = true;
    bool initialised = false;

    LedEvent eventQueue[LED_EVENT_QUEUE_SIZE];
    uint8_t queueHead = 0;
    uint8_t queueTail = 0;
    uint8_t queueCount = 0;

    LedPatternStep currentPattern[4];
    uint8_t patternLength = 0;
    uint8_t patternPosition = 0;
    uint32_t stepStartedAt = 0;
    bool patternRunning = false;

    bool enqueueEvent(LedEvent event);
    bool dequeueEvent(LedEvent& event);

    void startPattern(LedEvent event);
    void setLed(bool on);
    void processPattern();
};
