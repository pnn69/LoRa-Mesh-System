
#pragma once

/*
 * RadioDriver.h
 *
 * Hardware-independent interface for the bridge radio.
 *
 * The current implementation uses the T-Beam SX1276.
 * The mesh and bridge application do not need to know
 * the details of the SX1276 hardware.
 */

#include <Arduino.h>

// ============================================================
// RADIO CONFIGURATION
// ============================================================

struct RadioConfig
{
    float frequencyMHz = 868.4f;
    float bandwidthKHz = 125.0f;

    uint8_t spreadingFactor = 7;
    uint8_t codingRate = 5;

    uint8_t syncWord = 0x12;
    int8_t outputPowerDbm = 20;

    uint16_t preambleLength = 8;
};

// ============================================================
// RADIO DRIVER
// ============================================================

class RadioDriver
{
public:

    /*
     * Initialise SPI and the SX1276 radio.
     *
     * Returns true only if radio initialisation and
     * continuous receive mode both start successfully.
     */
    bool begin(const RadioConfig& config);

    /*
     * Transmit one packet.
     *
     * The function returns the radio to receive mode
     * after transmission.
     */
    bool transmit(String& packet);

    /*
     * Read a packet if one has arrived.
     *
     * Returns immediately when no packet is waiting.
     */
    bool receive(
        String& packet,
        int16_t& rssi,
        float& snr
    );

    /*
     * Explicitly start continuous receive mode.
     */
    bool startReceive();

    /*
     * Put the radio to sleep.
     */
    bool sleep();

    /*
     * Return whether radio initialisation succeeded.
     */
    bool isReady() const;

    /*
     * Return the most recent RadioLib error code.
     */
    int16_t getLastError() const;

private:

    bool ready = false;
    int16_t lastError = 0;
};
