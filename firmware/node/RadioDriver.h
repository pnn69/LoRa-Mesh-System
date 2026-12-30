
#pragma once

/*
 * RadioDriver.h
 *
 * Hardware interface for the Wio-E5 Mini LoRa radio.
 *
 * This file defines the settings and functions used by the
 * rest of the firmware to communicate with the LoRa radio.
 *
 * The mesh protocol and routing code must not need to know
 * which physical radio hardware is being used.
 */

#include <Arduino.h>

/*
 * Radio configuration.
 *
 * These settings will eventually be populated from the central
 * node configuration file.
 *
 * The defaults preserve the agreed initial radio settings.
 */
struct RadioConfig
{
    // LoRa frequency in MHz.
    float frequencyMHz = 868.4f;

    // LoRa bandwidth in kHz.
    float bandwidthKHz = 125.0f;

    // LoRa spreading factor.
    uint8_t spreadingFactor = 7;

    // LoRa coding rate denominator.
    // 5 means coding rate 4/5.
    uint8_t codingRate = 5;

    // LoRa sync word.
    uint8_t syncWord = 0x12;

    // Transmit output power in dBm.
    int8_t outputPowerDbm = 20;

    // LoRa preamble length.
    uint16_t preambleLength = 8;

    // TCXO voltage.
    // Zero means no external TCXO voltage is configured.
    float tcxoVoltage = 0.0f;
};


/*
 * RadioDriver
 *
 * Provides a hardware-independent interface for the node
 * firmware to communicate with its LoRa radio.
 *
 * The current implementation uses the STM32WLx radio built
 * into the Wio-E5 Mini.
 */
class RadioDriver
{
public:

    /*
     * Initialise the radio using the supplied configuration.
     *
     * Returns true when the radio initialises successfully.
     */
    bool begin(const RadioConfig& config);


    /*
     * Transmit a complete text packet.
     *
     * The packet is transmitted exactly as supplied.
     * JSON encoding is handled by MeshProtocol.
     *
     * Returns true when RadioLib reports successful transmission.
     */
    bool transmit(String& packet);


    /*
     * Check whether a received packet is waiting.
     *
     * When a packet is available, this function reads it into
     * the supplied String and reports its RSSI and SNR.
     *
     * Returns true when a packet was successfully read.
     */
    bool receive(
        String& packet,
        int16_t& rssi,
        float& snr
    );


    /*
     * Put the radio into receive mode.
     *
     * Normally this is called automatically after transmission
     * and after reading a received packet.
     */
    bool startReceive();


    /*
     * Put the radio into sleep mode.
     *
     * This will be useful later for battery-powered mailbox
     * firmware, although ordinary mesh nodes will normally
     * remain in receive mode.
     */
    bool sleep();


    /*
     * Return whether the radio has been initialised.
     */
    bool isReady() const;


    /*
     * Return the last RadioLib status code.
     *
     * RADIOLIB_ERR_NONE means success.
     */
    int16_t getLastError() const;


private:

    // True after successful radio initialisation.
    bool ready = false;

    // Last status code returned by RadioLib.
    int16_t lastError = 0;

    // Save the active radio configuration.
    RadioConfig activeConfig;

    /*
     * Configure the RF switch pins and operating modes
     * required by the Wio-E5 Mini.
     */
    void configureRfSwitch();
};
