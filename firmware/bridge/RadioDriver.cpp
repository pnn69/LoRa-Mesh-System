
/*
 * RadioDriver.cpp
 *
 * TTGO T-Beam V1.0 SX1276 radio implementation.
 *
 * The pin assignments and radio configuration are based
 * on the previously working bridge firmware.
 *
 * This file handles radio hardware only.
 * MQTT, mesh routing and command handling are separate.
 */

#include "RadioDriver.h"
#include "Config.h"

#include <RadioLib.h>
#include <SPI.h>

// ============================================================
// SPI AND RADIO HARDWARE
// ============================================================

/*
 * Use the ESP32 VSPI peripheral with the pin assignments
 * from the previously working T-Beam firmware.
 */
static SPIClass loraSPI(VSPI);

/*
 * Construct the SX1276 radio module.
 *
 * Pin order:
 * CS, DIO0, RESET, DIO1, SPI interface.
 *
 * DIO1 is not connected on this board configuration.
 */
static SX1276 radio = new Module(
    PIN_LORA_CS,
    PIN_LORA_DIO0,
    PIN_LORA_RST,
    RADIOLIB_NC,
    loraSPI
);

/*
 * Set by the RadioLib interrupt callback when a packet
 * has arrived.
 *
 * Actual packet reading is done in the normal loop.
 */
static volatile bool packetReceivedFlag = false;

/*
 * RadioLib receive callback.
 *
 * Keep interrupt callbacks short. Do not parse JSON,
 * print messages or perform mesh routing here.
 */
static void onPacketReceived()
{
    packetReceivedFlag = true;
}

// ============================================================
// INITIALISATION
// ============================================================

/*
 * Initialise the T-Beam SPI interface and SX1276.
 *
 * The radio settings are supplied through RadioConfig.
 *
 * Returns true when the radio is ready to receive packets.
 */
bool RadioDriver::begin(const RadioConfig& config)
{
    ready = false;
    packetReceivedFlag = false;

    // Initialise SPI using the confirmed T-Beam pins.
    loraSPI.begin(
        PIN_LORA_SCK,
        PIN_LORA_MISO,
        PIN_LORA_MOSI,
        PIN_LORA_CS
    );

    /*
     * Configure the SX1276 LoRa modem.
     *
     * The ConfigLoRa_t structure is the same RadioLib
     * configuration style used by the old bridge.
     */
    ConfigLoRa_t radioConfig;

    // RadioLib expects frequency in MHz.
    radioConfig.frequency = config.frequencyMHz;

    // RadioLib expects bandwidth in kHz.
    radioConfig.bandwidth = config.bandwidthKHz;
    // Set spreading factor.
    radioConfig.spreadingFactor = config.spreadingFactor;

    // Set coding rate.
    radioConfig.codingRate = config.codingRate;

    // Set LoRa sync word.
    radioConfig.syncWord = config.syncWord;

    // Set transmit power in dBm.
    radioConfig.power = config.outputPowerDbm;

    // Set preamble length.
    radioConfig.preambleLength = config.preambleLength;

    // Initialise the SX1276.
    lastError = radio.begin(radioConfig);

    if (lastError != RADIOLIB_ERR_NONE)
    {
        return false;
    }

    // Register the packet-received interrupt callback.
    radio.setPacketReceivedAction(onPacketReceived);

    ready = true;

    // Start listening for incoming LoRa packets.
    if (!startReceive())
    {
        ready = false;
        return false;
    }

    return true;
}

// ============================================================
// TRANSMISSION
// ============================================================

/*
 * Transmit one complete LoRa packet.
 *
 * RadioLib's transmit operation is blocking.
 *
 * After transmission, the radio is returned to receive mode.
 */
bool RadioDriver::transmit(String& packet)
{
    if (!ready)
    {
        return false;
    }

    if (packet.length() == 0 ||
        packet.length() > BRIDGE_MAX_PACKET_SIZE)
    {
        return false;
    }

    // Perform the transmission.
    lastError = radio.transmit(packet);

    bool transmitSucceeded =
        (lastError == RADIOLIB_ERR_NONE);

    // Return to receive mode, even after a TX error.
    if (!startReceive())
    {
        return false;
    }

    return transmitSucceeded;
}

// ============================================================
// RECEPTION
// ============================================================

/*
 * Read a packet when the receive callback indicates
 * that one has arrived.
 *
 * Returns false if no packet is waiting or if reading fails.
 */
bool RadioDriver::receive(
    String& packet,
    int16_t& rssi,
    float& snr
)
{
    if (!ready)
    {
        return false;
    }

    if (!packetReceivedFlag)
    {
        return false;
    }

    // Clear the notification before reading the packet.
    packetReceivedFlag = false;

    // Read the received packet.
    lastError = radio.readData(packet);

    if (lastError != RADIOLIB_ERR_NONE)
    {
        // Attempt to restore continuous reception.
        startReceive();
        return false;
    }

    // Read radio reception measurements.
    rssi = static_cast<int16_t>(radio.getRSSI());
    snr = radio.getSNR();

    // Reject oversized packets.
    if (packet.length() > BRIDGE_MAX_PACKET_SIZE)
    {
        packet = "";
        return false;
    }

    // Restart reception after a successful packet read.
    if (!startReceive())
    {
        return false;
    }

    return true;
}

// ============================================================
// RECEIVE MODE
// ============================================================

/*
 * Start continuous receive mode.
 *
 * The callback sets packetReceivedFlag when a packet arrives.
 */
bool RadioDriver::startReceive()
{
    if (!ready && lastError != RADIOLIB_ERR_NONE)
    {
        return false;
    }

    packetReceivedFlag = false;

    lastError = radio.startReceive();

    return (lastError == RADIOLIB_ERR_NONE);
}

// ============================================================
// POWER MANAGEMENT
// ============================================================

/*
 * Put the SX1276 into sleep mode.
 */
bool RadioDriver::sleep()
{
    if (!ready)
    {
        return false;
    }

    packetReceivedFlag = false;

    lastError = radio.sleep();

    return (lastError == RADIOLIB_ERR_NONE);
}

// ============================================================
// STATUS
// ============================================================

/*
 * Report whether radio initialisation succeeded.
 */
bool RadioDriver::isReady() const
{
    return ready;
}

/*
 * Return the most recent RadioLib error code.
 */
int16_t RadioDriver::getLastError() const
{
    return lastError;
}
