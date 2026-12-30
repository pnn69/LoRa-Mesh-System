
/*
 * RelayController.cpp
 *
 * Implementation of optional relay control.
 *
 * The relay is active HIGH and inactive LOW.
 *
 * The controller uses millis() to switch the relay off
 * automatically without blocking the mesh firmware.
 */

#include "RelayController.h"


/*
 * Initialise the relay controller.
 *
 * If the node has no relay hardware, the function returns
 * without configuring the relay pin.
 *
 * If relay hardware is present, the output is configured
 * and immediately placed in its inactive LOW state.
 */
void RelayController::begin(
    bool hasRelay,
    uint32_t relayPin,
    uint32_t maximumPulseMs
)
{
    // Store whether relay hardware exists on this node.
    relayAvailable = hasRelay;

    // Store the configured relay pin.
    relayOutputPin = relayPin;

    // Store the maximum permitted activation duration.
    this->maximumPulseMs = maximumPulseMs;

    // Start in the inactive state.
    relayActive = false;

    // No active switch-off timer exists yet.
    switchOffAt = 0;

    // Mark the controller as initialised.
    initialised = true;

    /*
     * A node without a relay must not initialise the pin.
     *
     * It remains fully capable of mesh communication
     * and repeater operation.
     */
    if (!relayAvailable)
    {
        return;
    }

    // Configure the relay output.
    pinMode(relayOutputPin, OUTPUT);

    // Ensure the relay is inactive at startup.
    digitalWrite(relayOutputPin, LOW);
}


/*
 * Activate the relay for a specified duration.
 *
 * The requested duration is limited to the configured
 * maximum activation time.
 *
 * millis() is used instead of delay(), allowing the node
 * to continue receiving and forwarding mesh messages.
 */
bool RelayController::activate(uint32_t durationMs)
{
    // The controller must be initialised first.
    if (!initialised)
    {
        return false;
    }

    // A node without relay hardware cannot activate a relay.
    if (!relayAvailable)
    {
        return false;
    }

    // A zero-duration activation is not permitted.
    if (durationMs == 0)
    {
        return false;
    }

    // Limit the requested duration to the configured maximum.
    if (durationMs > maximumPulseMs)
    {
        durationMs = maximumPulseMs;
    }

    // Switch the relay on.
    digitalWrite(relayOutputPin, HIGH);

    // Record the active state.
    relayActive = true;

    // Calculate the automatic switch-off time.
    switchOffAt = millis() + durationMs;

    return true;
}


/*
 * Switch the relay off immediately.
 *
 * This function is safe to call even when the relay is
 * already inactive or the node has no relay hardware.
 */
void RelayController::deactivate()
{
    // Nothing to control if initialisation has not occurred.
    if (!initialised)
    {
        return;
    }

    // Only manipulate the pin if relay hardware exists.
    if (relayAvailable)
    {
        digitalWrite(relayOutputPin, LOW);
    }

    // Record the inactive state.
    relayActive = false;

    // Clear the automatic switch-off timer.
    switchOffAt = 0;
}


/*
 * Check whether the relay activation time has expired.
 *
 * This function must be called frequently from loop().
 *
 * The signed subtraction makes the time comparison safe
 * when millis() eventually wraps around.
 */
void RelayController::update()
{
    // Nothing to update before initialisation.
    if (!initialised)
    {
        return;
    }

    // Nothing to update if the node has no relay.
    if (!relayAvailable)
    {
        return;
    }

    // Only check the timer while the relay is active.
    if (!relayActive)
    {
        return;
    }

    /*
     * Check whether the scheduled switch-off time has arrived.
     *
     * Signed subtraction handles millis() rollover.
     */
    if (static_cast<int32_t>(millis() - switchOffAt) >= 0)
    {
        deactivate();
    }
}


/*
 * Report whether relay hardware is configured.
 */
bool RelayController::hasRelay() const
{
    return relayAvailable;
}


/*
 * Report whether the relay is currently active.
 */
bool RelayController::isActive() const
{
    return relayActive;
}


/*
 * Return the configured maximum relay activation duration.
 */
uint32_t RelayController::getMaximumPulseMs() const
{
    return maximumPulseMs;
}
