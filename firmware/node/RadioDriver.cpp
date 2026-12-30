
/*
 * RadioDriver.cpp
 *
 * Wio-E5 Mini radio hardware implementation.
 *
 * Uses RadioLib's STM32WLx driver to communicate with the
 * LoRa radio integrated into the STM32WLE5JC microcontroller.
 *
 * This file is responsible only for radio communication.
 * Mesh routing, packet validation and command processing
 * are handled by other firmware components.
 */

#include "RadioDriver.h"

#include <RadioLib.h>


// ------------------------------------------------------------
// RADIO HARDWARE
// ------------------------------------------------------------

/*
 * The Wio-E5 Mini contains an integrated STM32WL LoRa radio.
 *
 * RadioLib provides a special module constructor for this
 * hardware, so no external SPI pins are required here.
 */
static STM32WLx radio = new STM32WLx_Module();


/*
 * Set when RadioLib reports that a packet has been received.
 *
 * This variable is volatile because it is changed by the
 * radio interrupt callback.
 *
 * The callback deliberately does very little work.
 * Packet reading and processing happen in the normal loop.
 */
static volatile bool packetReceivedFlag = false;


/*
 * RadioLib calls this function when a packet has been received.
 *
 * IMPORTANT:
 * Do not decode JSON, print lengthy messages or run mesh routing
 * from this callback. Keep interrupt callbacks short.
 */
static void onPacketReceived()
{
    packetReceivedFlag = true;
}


// ------------------------------------------------------------
// RADIO INITIALISATION
// ------------------------------------------------------------

/*
 * Configure the Wio-E5 Mini RF switch.
 *
 * PA4 and PA5 control the RF path on the Wio-E5 Mini.
 *
 * The operating modes used here are:
 *
 * IDLE   - Both RF switch controls LOW.
 * RX     - PA4 HIGH, PA5 LOW.
 * TX HP  - PA4 LOW, PA5 HIGH.
 *
 * The high-power TX path is selected for transmission.
 *
 * IMPORTANT:
 * This switch configuration is specific to the Wio-E5 Mini.
 * Other STM32WL boards may require a different configuration.
 */
void RadioDriver::configureRfSwitch()
{
    static const uint32_t rfSwitchPins[] =
    {
        PA4,
        PA5,
        RADIOLIB_NC,
        RADIOLIB_NC,
        RADIOLIB_NC
    };

    static const Module::RfSwitchMode_t rfSwitchTable[] =
    {
        { STM32WLx::MODE_IDLE,  { LOW,  LOW } },
        { STM32WLx::MODE_RX,    { HIGH, LOW } },
        { STM32WLx::MODE_TX_HP, { LOW,  HIGH } },
        END_OF_MODE_TABLE
    };

    radio.setRfSwitchTable(rfSwitchPins, rfSwitchTable);
}


/*
 * Initialise the LoRa radio.
 *
 * The supplied RadioConfig contains the radio settings.
 *
 * Initialisation sequence:
 *
 * 1. Save the supplied configuration.
 * 2. Configure the Wio-E5 Mini RF switch.
 * 3. Initialise the STM32WL radio with the LoRa settings.
 * 4. Register the packet-received callback.
 * 5. Start listening for incoming packets.
 *
 * Returns true only if all required initialisation steps
 * succeed.
 */
bool RadioDriver::begin(const RadioConfig& config)
{
    // Save the settings so they remain available to the driver.
    activeConfig = config;

    // Do not report the radio as ready until everything works.
    ready = false;

    // Clear any previous receive notification.
    packetReceivedFlag = false;

    /*
    * Enable the Wio-E5 Mini's external 32 MHz TCXO.
    *
    * PB0 controls the TCXO supply on this board.
    * The oscillator must be powered before radio initialisation.
    */
    pinMode(PB0, OUTPUT);
    digitalWrite(PB0, HIGH);

    // Allow the TCXO supply and oscillator to stabilise.
    delay(10);

    // Configure the board-specific RF switch.
    configureRfSwitch();
    /*
     * Initialise the LoRa radio.
     *
     * Parameter order:
     * frequency, bandwidth, spreading factor, coding rate,
     * sync word, output power, preamble length, TCXO voltage,
     * use regulator LDO.
     *
     * The Wio-E5 Mini uses the integrated STM32WL radio.
     * No external TCXO voltage is configured by default.
     */
    lastError = radio.begin(
        activeConfig.frequencyMHz,
        activeConfig.bandwidthKHz,
        activeConfig.spreadingFactor,
        activeConfig.codingRate,
        activeConfig.syncWord,
        activeConfig.outputPowerDbm,
        activeConfig.preambleLength,
        activeConfig.tcxoVoltage,
        false
    );

    // Stop if RadioLib reports an initialisation error.
    if (lastError != RADIOLIB_ERR_NONE)
    {
        return false;
    }

    /*
     * Register the callback that RadioLib invokes when
     * a packet has been received.
     */
    radio.setPacketReceivedAction(onPacketReceived);

    // Mark the radio ready before starting receive mode.
    ready = true;

    // Start listening for incoming LoRa packets.
    if (!startReceive())
    {
        ready = false;
        return false;
    }

    return true;
}


// ------------------------------------------------------------
// TRANSMISSION
// ------------------------------------------------------------

/*
 * Transmit one complete packet.
 *
 * This function uses RadioLib's blocking transmit operation.
 * It returns after the radio has completed the transmission
 * or reported an error.
 *
 * The radio is then returned to receive mode.
 *
 * The caller should only mark a mesh message as forwarded
 * after this function returns true.
 */
bool RadioDriver::transmit(String& packet)
{
    // Reject transmission if the radio is not initialised.
    if (!ready)
    {
        return false;
    }

    // Reject empty packets.
    if (packet.length() == 0)
    {
        return false;
    }

    /*
     * Transmit the supplied packet.
     *
     * RadioLib returns RADIOLIB_ERR_NONE on success.
     */
    lastError = radio.transmit(packet);

    // Remember whether transmission succeeded.
    bool transmitSucceeded =
        (lastError == RADIOLIB_ERR_NONE);

    /*
     * Return to receive mode after transmission.
     *
     * Do this even if transmission failed, so the node
     * does not remain unavailable for incoming packets.
     */
    if (!startReceive())
    {
        return false;
    }

    return transmitSucceeded;
}


// ------------------------------------------------------------
// RECEPTION
// ------------------------------------------------------------

/*
 * Read a received packet.
 *
 * This function is called regularly from the normal firmware
 * loop. It does not wait for a packet to arrive.
 *
 * When no packet has arrived, it immediately returns false.
 *
 * When a packet has arrived:
 *
 * 1. Clear the receive notification flag.
 * 2. Read the packet into the supplied String.
 * 3. Read the received signal strength (RSSI).
 * 4. Read the signal-to-noise ratio (SNR).
 * 5. Return the radio to receive mode.
 *
 * The caller can then pass the packet to MeshProtocol and
 * MeshRouter for validation and routing.
 */
bool RadioDriver::receive(
    String& packet,
    int16_t& rssi,
    float& snr
)
{
    // Reject reception if the radio is not initialised.
    if (!ready)
    {
        return false;
    }

    // No packet notification means there is nothing to read.
    if (!packetReceivedFlag)
    {
        return false;
    }

    // Clear the notification before reading the packet.
    packetReceivedFlag = false;

    // Read the received packet.
    lastError = radio.readData(packet);

    // Check whether the packet was read successfully.
    if (lastError != RADIOLIB_ERR_NONE)
    {
        // Attempt to continue listening after a read error.
        startReceive();
        return false;
    }

    // Retrieve received signal strength in dBm.
    rssi = static_cast<int16_t>(radio.getRSSI());

    // Retrieve signal-to-noise ratio in dB.
    snr = radio.getSNR();

    /*
     * Keep the radio in receive mode.
     *
     * RadioLib 7.x maintains receive mode after readData()
     * on this radio family, so no explicit restart is needed
     * here in the normal successful receive path.
     */

    return true;
}


// ------------------------------------------------------------
// RECEIVE MODE
// ------------------------------------------------------------

/*
 * Start continuous reception.
 *
 * The radio will listen for incoming packets and set
 * packetReceivedFlag when a packet arrives.
 */
bool RadioDriver::startReceive()
{
    // Radio must be initialised before reception can start.
    if (!ready && lastError != RADIOLIB_ERR_NONE)
    {
        return false;
    }

    // Clear an old notification before starting reception.
    packetReceivedFlag = false;

    // Ask RadioLib to start receiving packets.
    lastError = radio.startReceive();

    return (lastError == RADIOLIB_ERR_NONE);
}


// ------------------------------------------------------------
// POWER MANAGEMENT
// ------------------------------------------------------------

/*
 * Put the radio into sleep mode.
 *
 * This will later be used by the battery-powered mailbox.
 *
 * Ordinary mesh nodes should normally remain in receive mode
 * so that they can receive and forward messages.
 */
bool RadioDriver::sleep()
{
    if (!ready)
    {
        return false;
    }

    // Clear any pending receive notification.
    packetReceivedFlag = false;

    // Put the radio into sleep mode.
    lastError = radio.sleep();

    return (lastError == RADIOLIB_ERR_NONE);
}


// ------------------------------------------------------------
// STATUS
// ------------------------------------------------------------

/*
 * Report whether radio initialisation succeeded.
 */
bool RadioDriver::isReady() const
{
    return ready;
}


/*
 * Return the most recent RadioLib status code.
 *
 * This is useful for diagnostic logging.
 */
int16_t RadioDriver::getLastError() const
{
    return lastError;
}
