
#pragma once

/*
 * RelayController.h
 *
 * Controls an optional relay connected to a Wio-E5 node.
 *
 * Relay hardware:
 *   Pin: D9
 *   Active state: HIGH
 *   Inactive state: LOW
 *
 * A node without relay hardware can still operate as a
 * normal mesh node or repeater.
 */

#include <Arduino.h>

class RelayController
{
public:

    /*
     * Initialise the relay controller.
     *
     * hasRelay:
     *   true  = this node has relay hardware.
     *   false = this node has no relay hardware.
     *
     * relayPin:
     *   The configured relay output pin.
     *
     * maximumPulseMs:
     *   Maximum permitted relay activation time.
     */
    void begin(
        bool hasRelay,
        uint32_t relayPin,
        uint32_t maximumPulseMs = 60000UL
    );


    /*
     * Activate the relay for the requested duration.
     *
     * The requested duration is limited to maximumPulseMs.
     *
     * Returns false if this node has no relay or the
     * requested duration is zero.
     */
    bool activate(uint32_t durationMs);


    /*
     * Switch the relay off immediately.
     */
    void deactivate();


    /*
     * Must be called regularly from loop().
     *
     * Automatically switches the relay off when its
     * activation time has expired.
     */
    void update();


    /*
     * Return whether this node has relay hardware.
     */
    bool hasRelay() const;


    /*
     * Return whether the relay is currently active.
     */
    bool isActive() const;


    /*
     * Return the configured maximum activation time.
     */
    uint32_t getMaximumPulseMs() const;


private:

    // True only when this node has relay hardware.
    bool relayAvailable = false;

    // True while the relay output is active.
    bool relayActive = false;

    // Configured relay output pin.
    uint32_t relayOutputPin = 0;

    // Maximum permitted activation time in milliseconds.
    uint32_t maximumPulseMs = 60000UL;

    // Time at which the relay must switch off.
    uint32_t switchOffAt = 0;

    // True after the controller has been initialised.
    bool initialised = false;
};
