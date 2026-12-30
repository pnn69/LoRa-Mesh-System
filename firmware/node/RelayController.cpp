
/*
 * RelayController.cpp
 *
 * Flexible multi-relay controller implementation.
 *
 * All relay outputs are controlled without delay().
 * This allows the mesh firmware to continue receiving,
 * forwarding and processing radio packets.
 */

#include "RelayController.h"


// ------------------------------------------------------------
// INITIALISATION
// ------------------------------------------------------------

/*
 * Initialise all configured relay channels.
 *
 * Only enabled channels are configured as GPIO outputs.
 *
 * Invalid configurations are skipped:
 * - Relay number zero.
 * - Duplicate relay numbers.
 * - Duplicate physical GPIO pins.
 * - More than RELAY_MAX_CHANNELS channels.
 *
 * All successfully configured relays start inactive.
 */
void RelayController::begin(
    const RelayChannelConfig* channels,
    uint8_t channelCount,
    uint32_t maximumActivationMs
)
{
    // Reset the current controller state.
    relayCount = 0;
    initialised = false;

    // Store the maximum activation time.
    this->maximumActivationMs = maximumActivationMs;

    if (this->maximumActivationMs == 0)
    {
        this->maximumActivationMs = 60000UL;
    }

    // Clear all previous channel states.
    for (uint8_t i = 0; i < RELAY_MAX_CHANNELS; i++)
    {
        relayChannels[i] = RelayChannelState();
    }

    // No configuration array means no relay hardware.
    if (channels == nullptr)
    {
        initialised = true;
        return;
    }

    // Limit the number of channels to the supported maximum.
    if (channelCount > RELAY_MAX_CHANNELS)
    {
        channelCount = RELAY_MAX_CHANNELS;
    }

    // Examine each supplied relay configuration.
    for (uint8_t i = 0; i < channelCount; i++)
    {
        const RelayChannelConfig& config = channels[i];

        // Ignore disabled relay channels.
        if (!config.enabled)
        {
            continue;
        }

        // Logical relay number zero is reserved as invalid.
        if (config.relayNumber == 0)
        {
            continue;
        }

        bool duplicate = false;

        // Check for duplicate logical relay numbers or pins.
        for (uint8_t j = 0; j < relayCount; j++)
        {
            if (
                relayChannels[j].config.relayNumber ==
                    config.relayNumber ||
                relayChannels[j].config.pin == config.pin
            )
            {
                duplicate = true;
                break;
            }
        }

        // Do not initialise conflicting configurations.
        if (duplicate)
        {
            continue;
        }

        // Store the configuration in the next free slot.
        RelayChannelState& channel = relayChannels[relayCount];

        channel.config = config;
        channel.active = false;
        channel.switchOffAt = 0;

        // Configure the physical output.
        pinMode(channel.config.pin, OUTPUT);

        // Immediately set the inactive output level.
        writeInactive(channel);

        channel.initialised = true;

        // Count this successfully configured relay.
        relayCount++;
    }

    // Mark the controller as ready.
    initialised = true;
}


// ------------------------------------------------------------
// RELAY LOOKUP
// ------------------------------------------------------------

/*
 * Find a configured relay by logical relay number.
 *
 * This allows mesh commands to refer to relay 1, relay 2,
 * etc., without knowing the physical GPIO pin.
 */
RelayChannelState* RelayController::findRelay(
    uint8_t relayNumber
)
{
    if (!initialised)
    {
        return nullptr;
    }

    for (uint8_t i = 0; i < relayCount; i++)
    {
        if (
            relayChannels[i].config.relayNumber == relayNumber &&
            relayChannels[i].initialised
        )
        {
            return &relayChannels[i];
        }
    }

    return nullptr;
}


/*
 * Const version of relay lookup.
 *
 * Used by functions that only inspect relay state.
 */
const RelayChannelState* RelayController::findRelay(
    uint8_t relayNumber
) const
{
    if (!initialised)
    {
        return nullptr;
    }

    for (uint8_t i = 0; i < relayCount; i++)
    {
        if (
            relayChannels[i].config.relayNumber == relayNumber &&
            relayChannels[i].initialised
        )
        {
            return &relayChannels[i];
        }
    }

    return nullptr;
}


// ------------------------------------------------------------
// PHYSICAL OUTPUT CONTROL
// ------------------------------------------------------------

/*
 * Write the inactive electrical level to a relay output.
 *
 * Active HIGH:
 *   Inactive = LOW.
 *
 * Active LOW:
 *   Inactive = HIGH.
 */
void RelayController::writeInactive(
    RelayChannelState& channel
)
{
    uint8_t inactiveLevel =
        channel.config.activeHigh ? LOW : HIGH;

    digitalWrite(channel.config.pin, inactiveLevel);
}


/*
 * Write the active electrical level to a relay output.
 *
 * Active HIGH:
 *   Active = HIGH.
 *
 * Active LOW:
 *   Active = LOW.
 */
void RelayController::writeActive(
    RelayChannelState& channel
)
{
    uint8_t activeLevel =
        channel.config.activeHigh ? HIGH : LOW;

    digitalWrite(channel.config.pin, activeLevel);
}


// ------------------------------------------------------------
// SWITCH RELAY ON
// ------------------------------------------------------------

/*
 * Switch a relay on.
 *
 * The automatic switch-off timer is set to the maximum
 * configured activation duration.
 *
 * This prevents a lost OFF command from leaving a relay
 * permanently energised.
 */
bool RelayController::setOn(uint8_t relayNumber)
{
    RelayChannelState* channel = findRelay(relayNumber);

    if (channel == nullptr)
    {
        return false;
    }

    // Activate the physical output.
    writeActive(*channel);

    channel->active = true;

    // Start the maximum activation safety timer.
    channel->switchOffAt =
        millis() + maximumActivationMs;

    return true;
}


// ------------------------------------------------------------
// SWITCH RELAY OFF
// ------------------------------------------------------------

/*
 * Switch a relay off immediately.
 *
 * Also clears its automatic switch-off timer.
 */
bool RelayController::setOff(uint8_t relayNumber)
{
    RelayChannelState* channel = findRelay(relayNumber);

    if (channel == nullptr)
    {
        return false;
    }

    // Set the output to its inactive electrical level.
    writeInactive(*channel);

    channel->active = false;
    channel->switchOffAt = 0;

    return true;
}


// ------------------------------------------------------------
// PULSE RELAY
// ------------------------------------------------------------

/*
 * Activate a relay for a specified duration.
 *
 * The requested duration is limited to the configured
 * maximum activation time.
 *
 * A zero-duration request is rejected.
 */
bool RelayController::pulse(
    uint8_t relayNumber,
    uint32_t durationMs
)
{
    RelayChannelState* channel = findRelay(relayNumber);

    if (channel == nullptr)
    {
        return false;
    }

    // Reject an invalid duration.
    if (durationMs == 0)
    {
        return false;
    }

    // Enforce the configured maximum duration.
    if (durationMs > maximumActivationMs)
    {
        durationMs = maximumActivationMs;
    }

    // Activate the physical output.
    writeActive(*channel);

    channel->active = true;

    // Calculate the automatic switch-off deadline.
    channel->switchOffAt = millis() + durationMs;

    return true;
}


/*
 * Compatibility helper for the original single-relay design.
 *
 * This activates logical relay number 1.
 */
bool RelayController::activate(uint32_t durationMs)
{
    return pulse(1, durationMs);
}


// ------------------------------------------------------------
// AUTOMATIC SWITCH-OFF
// ------------------------------------------------------------

/*
 * Check every relay's automatic switch-off timer.
 *
 * Call this regularly from loop().
 *
 * The signed subtraction handles millis() rollover.
 */
void RelayController::update()
{
    if (!initialised)
    {
        return;
    }

    uint32_t currentTime = millis();

    for (uint8_t i = 0; i < relayCount; i++)
    {
        RelayChannelState& channel = relayChannels[i];

        if (!channel.active)
        {
            continue;
        }

        if (
            static_cast<int32_t>(
                currentTime - channel.switchOffAt
            ) >= 0
        )
        {
            writeInactive(channel);

            channel.active = false;
            channel.switchOffAt = 0;
        }
    }
}


// ------------------------------------------------------------
// ALL RELAYS OFF
// ------------------------------------------------------------

/*
 * Switch every configured relay off.
 *
 * Useful for controlled shutdown and safety handling.
 */
void RelayController::deactivateAll()
{
    if (!initialised)
    {
        return;
    }

    for (uint8_t i = 0; i < relayCount; i++)
    {
        RelayChannelState& channel = relayChannels[i];

        writeInactive(channel);

        channel.active = false;
        channel.switchOffAt = 0;
    }
}


// ------------------------------------------------------------
// STATUS
// ------------------------------------------------------------

/*
 * Check whether a logical relay is configured.
 */
bool RelayController::hasRelay(uint8_t relayNumber) const
{
    return findRelay(relayNumber) != nullptr;
}


/*
 * Report whether a logical relay is currently active.
 */
bool RelayController::isActive(uint8_t relayNumber) const
{
    const RelayChannelState* channel =
        findRelay(relayNumber);

    if (channel == nullptr)
    {
        return false;
    }

    return channel->active;
}


/*
 * Return the number of successfully configured relay channels.
 */
uint8_t RelayController::getRelayCount() const
{
    return relayCount;
}


/*
 * Return the maximum permitted activation time.
 */
uint32_t RelayController::getMaximumActivationMs() const
{
    return maximumActivationMs;
}
