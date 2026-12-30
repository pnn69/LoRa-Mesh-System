
#pragma once

/*
 * RelayController.h
 *
 * Flexible multi-relay controller.
 *
 * Each relay has:
 * - A logical relay number.
 * - A physical GPIO pin.
 * - An enabled/disabled setting.
 * - A configurable active output level.
 *
 * The same controller can be used on different node hardware.
 */

#include <Arduino.h>

// Maximum number of relay channels supported by this controller.
static constexpr uint8_t RELAY_MAX_CHANNELS = 4;


// Configuration for one physical relay output.
struct RelayChannelConfig
{
    // Logical relay number used in mesh commands.
    uint8_t relayNumber = 0;

    // Physical microcontroller GPIO pin.
    uint32_t pin = 0;

    // Whether this relay is available on this node.
    bool enabled = false;

    // true: HIGH activates the relay.
    // false: LOW activates the relay.
    bool activeHigh = true;
};


// Runtime information for one relay.
struct RelayChannelState
{
    RelayChannelConfig config;

    // Current logical output state.
    bool active = false;

    // Automatic switch-off deadline.
    uint32_t switchOffAt = 0;

    // Whether this channel was successfully configured.
    bool initialised = false;
};


class RelayController
{
public:

    /*
     * Initialise all configured relay channels.
     *
     * channels:
     *   Array containing the relay configurations.
     *
     * channelCount:
     *   Number of entries in the configuration array.
     *
     * maximumActivationMs:
     *   Maximum permitted activation time for each relay.
     */
    void begin(
        const RelayChannelConfig* channels,
        uint8_t channelCount,
        uint32_t maximumActivationMs = 60000UL
    );


    /*
     * Switch a logical relay on.
     *
     * The relay automatically switches off after the
     * configured maximum activation time.
     */
    bool setOn(uint8_t relayNumber);


    /*
     * Switch a logical relay off immediately.
     */
    bool setOff(uint8_t relayNumber);


    /*
     * Activate a relay for a requested duration.
     *
     * The duration is limited to the configured maximum.
     */
    bool pulse(uint8_t relayNumber, uint32_t durationMs);


    /*
     * Compatibility helper.
     *
     * Activate relay 1 for the requested duration.
     */
    bool activate(uint32_t durationMs);


    /*
     * Update all relay timers.
     *
     * Must be called regularly from loop().
     */
    void update();


    /*
     * Switch all configured relays off.
     */
    void deactivateAll();


    /*
     * Check whether a logical relay is configured.
     */
    bool hasRelay(uint8_t relayNumber) const;


    /*
     * Return whether a logical relay is currently active.
     */
    bool isActive(uint8_t relayNumber) const;


    /*
     * Return the number of successfully configured relays.
     */
    uint8_t getRelayCount() const;


    /*
     * Return the configured maximum activation time.
     */
    uint32_t getMaximumActivationMs() const;


private:

    RelayChannelState relayChannels[RELAY_MAX_CHANNELS];

    uint8_t relayCount = 0;

    uint32_t maximumActivationMs = 60000UL;

    bool initialised = false;


    /*
     * Find a relay using its logical relay number.
     *
     * Returns nullptr when the relay is not configured.
     */
    RelayChannelState* findRelay(uint8_t relayNumber);


    /*
     * Find a relay using its logical relay number.
     *
     * Const version for read-only operations.
     */
    const RelayChannelState* findRelay(
        uint8_t relayNumber
    ) const;


    /*
     * Set the physical GPIO output to the inactive level.
     */
    void writeInactive(RelayChannelState& channel);


    /*
     * Set the physical GPIO output to the active level.
     */
    void writeActive(RelayChannelState& channel);
};
