
#include "LedController.h"

/*
 * Initialise the onboard LED output and clear the event queue.
 *
 * The LED pin and polarity are supplied by Config.h through main.cpp.
 * The LED is switched off after initialisation.
 */
void LedController::begin(uint32_t pin, bool activeHigh)
{
    // Store the configured LED pin and electrical polarity.
    ledPin = pin;
    ledActiveHigh = activeHigh;

    // Configure the LED pin as an output.
    pinMode(ledPin, OUTPUT);

    // Reset the event queue.
    queueHead = 0;
    queueTail = 0;
    queueCount = 0;

    // Reset the current LED pattern.
    patternRunning = false;
    patternPosition = 0;
    patternLength = 0;

    // Mark the controller as ready.
    initialised = true;

    // Switch the LED off.
    setLed(false);

    Serial.println("[LED] Controller initialised");
}

/*
 * Add an LED event to the queue.
 * Returns false if the queue is full.
 */
bool LedController::enqueueEvent(LedEvent event)
{
    if (!initialised || queueCount >= LED_EVENT_QUEUE_SIZE)
    {
        return false;
    }

    eventQueue[queueTail] = event;
    queueTail = (queueTail + 1) % LED_EVENT_QUEUE_SIZE;
    queueCount++;

    return true;
}

/*
 * Retrieve the oldest LED event from the queue.
 */
bool LedController::dequeueEvent(LedEvent& event)
{
    if (queueCount == 0)
    {
        return false;
    }

    event = eventQueue[queueHead];
    queueHead = (queueHead + 1) % LED_EVENT_QUEUE_SIZE;
    queueCount--;

    return true;
}

/*
 * Set the physical LED output.
 * The configured polarity determines the active level.
 */
void LedController::setLed(bool on)
{
    if (!initialised)
    {
        return;
    }

    bool outputHigh = on ? ledActiveHigh : !ledActiveHigh;
    digitalWrite(ledPin, outputHigh ? HIGH : LOW);
}

/*
 * Start the LED pattern associated with an event.
 *
 * RX_OTHER:   One short but clearly visible flash.
 * RX_LOCAL:   One long flash to identify a packet for this node.
 * TX_SUCCESS: Two clearly separated flashes.
 */

void LedController::startPattern(LedEvent event)
{
    patternPosition = 0;

    switch (event)
    {
        case LedEvent::RX_OTHER:
            currentPattern[0] = {true, 5};
            currentPattern[1] = {false, 100};
            patternLength = 1;
            break;

        case LedEvent::RX_LOCAL:
            currentPattern[0] = {true, 300};
            currentPattern[1] = {false, 100};
            patternLength = 1;
            break;

        case LedEvent::TX_SUCCESS:
            currentPattern[0] = {true, 5};
            currentPattern[1] = {false, 100};
            currentPattern[2] = {true, 5};
            currentPattern[3] = {false, 100};
            patternLength = 3;
            break;
    }

    patternRunning = true;
    stepStartedAt = millis();

    setLed(currentPattern[0].ledOn);
}


/*
 * Advance the current LED pattern without blocking.
 * Uses elapsed time to determine when each pattern step ends.
 */
void LedController::processPattern()
{
    if (!patternRunning)
    {
        return;
    }

    uint32_t now = millis();
    uint32_t elapsed = now - stepStartedAt;
    uint32_t required = currentPattern[patternPosition].durationMs;

    if (elapsed < required)
    {
        return;
    }

    patternPosition++;

    if (patternPosition >= patternLength)
    {
        patternRunning = false;
        setLed(false);
        return;
    }

    stepStartedAt = now;
    setLed(currentPattern[patternPosition].ledOn);
}

/*
 * Process queued events and update the current LED pattern.
 * Call this frequently from the main loop.
 */
void LedController::update()
{
    if (!initialised)
    {
        return;
    }

    processPattern();

    if (!patternRunning)
    {
        LedEvent event;

        if (dequeueEvent(event))
        {
            startPattern(event);
        }
    }
}

/*
 * Register reception of a packet not addressed locally.
 */
void LedController::receivedOther()
{
    enqueueEvent(LedEvent::RX_OTHER);
}

/*
 * Register reception of a packet addressed to this node.
 */
void LedController::receivedLocal()
{
    enqueueEvent(LedEvent::RX_LOCAL);
}

/*
 * Register a successful radio transmission.
 */
void LedController::transmitted()
{
    enqueueEvent(LedEvent::TX_SUCCESS);
}
