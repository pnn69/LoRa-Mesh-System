/*
 * main.cpp
 *
 * WIO-E5 MESH NODE APPLICATION
 *
 * First integration stage.
 *
 * This application connects:
 *   - Central node configuration
 *   - Wio-E5 radio driver
 *   - Mesh message protocol
 *   - Mesh router
 *   - Configurable relay controller
 *
 * Current functionality:
 *   - Initialise the radio.
 *   - Initialise the mesh router.
 *   - Initialise configured relay channels.
 *   - Receive LoRa packets.
 *   - Decode new-format mesh JSON packets.
 *   - Pass valid messages to the mesh router.
 *   - Display routing decisions on Serial.
 *
 * Not implemented in this stage:
 *   - Legacy packet compatibility.
 *   - Relay command execution.
 *   - Packet forwarding and retries.
 *   - Acknowledgement generation.
 *
 * These will be added in subsequent stages.
 */


// ============================================================
// 1. INCLUDES
// ============================================================

#include <Arduino.h>

#include "Config.h"
#include "RadioDriver.h"
#include "RelayController.h"

#include "../common/MeshProtocol.h"
#include "../common/MeshRouter.h"


// ============================================================
// 2. GLOBAL OBJECTS
// ============================================================

// Hardware-independent radio interface.
RadioDriver radio;

// Mesh routing engine.
MeshRouter meshRouter;

// Configurable relay controller.
RelayController relayController;


// ============================================================
// 3. RADIO CONFIGURATION
// ============================================================

/*
 * Build a RadioConfig using the settings from Config.h.
 *
 * This keeps all radio settings in one central location.
 */
RadioConfig createRadioConfig()
{
    RadioConfig config;

    config.frequencyMHz = NODE_RADIO_FREQUENCY_MHZ;
    config.bandwidthKHz = NODE_RADIO_BANDWIDTH_KHZ;
    config.spreadingFactor = NODE_RADIO_SPREADING_FACTOR;
    config.codingRate = NODE_RADIO_CODING_RATE;
    config.syncWord = NODE_RADIO_SYNC_WORD;
    config.outputPowerDbm = NODE_RADIO_OUTPUT_POWER_DBM;
    config.preambleLength = NODE_RADIO_PREAMBLE_LENGTH;
    config.tcxoVoltage = NODE_RADIO_TCXO_VOLTAGE;

    return config;
}


// ============================================================
// 4. DEBUG FUNCTIONS
// ============================================================

/*
 * Print a separator to make the Serial Monitor easier to read.
 */
void printSeparator()
{
    if (!NODE_DEBUG_ENABLED)
    {
        return;
    }

    Serial.println("----------------------------------------");
}


/*
 * Print the routing decision returned by MeshRouter.
 *
 * This is diagnostic output only.
 * Actual packet forwarding will be implemented later.
 */
void printRouteAction(MeshRouteAction action)
{
    if (!NODE_DEBUG_ENABLED)
    {
        return;
    }

    switch (action)
    {
        case MeshRouteAction::IGNORE:
            Serial.println("[MESH] Message ignored");
            break;

        case MeshRouteAction::DELIVER_LOCAL:
            Serial.println("[MESH] Message addressed to this node");
            break;

        case MeshRouteAction::FORWARD:
            Serial.println("[MESH] Message should be forwarded");
            break;

        case MeshRouteAction::DELIVER_AND_FORWARD:
            Serial.println("[MESH] Deliver locally and forward");
            break;

        case MeshRouteAction::REJECT:
            Serial.println("[MESH] Message rejected");
            break;

        default:
            Serial.println("[MESH] Unknown routing action");
            break;
    }
}


// ============================================================
// 5. RADIO INITIALISATION
// ============================================================

/*
 * Initialise the Wio-E5 LoRa radio.
 *
 * Returns true when the radio starts successfully.
 */
bool initialiseRadio()
{
    if (NODE_DEBUG_ENABLED)
    {
        Serial.println("[RADIO] Initialising LoRa radio...");
    }

    RadioConfig config = createRadioConfig();

    if (!radio.begin(config))
    {
        Serial.print("[RADIO] Initialisation failed. Error: ");
        Serial.println(radio.getLastError());

        return false;
    }

    if (NODE_DEBUG_ENABLED)
    {
        Serial.println("[RADIO] Initialisation successful");

        Serial.print("[RADIO] Frequency: ");
        Serial.print(config.frequencyMHz);
        Serial.println(" MHz");

        Serial.print("[RADIO] Spreading factor: ");
        Serial.println(config.spreadingFactor);

        Serial.print("[RADIO] Transmit power: ");
        Serial.print(config.outputPowerDbm);
        Serial.println(" dBm");
    }

    return true;
}


// ============================================================
// 6. RELAY INITIALISATION
// ============================================================

/*
 * Initialise the configured relay channels.
 *
 * A repeater-only node has NODE_RELAY_COUNT equal to zero.
 * In that case, no relay GPIO pins are initialised.
 */
void initialiseRelays()
{
    if (!NODE_HAS_RELAY || NODE_RELAY_COUNT == 0)
    {
        if (NODE_DEBUG_ENABLED)
        {
            Serial.println("[RELAY] No relay hardware configured");
        }

        return;
    }

    relayController.begin(
        NODE_RELAYS,
        NODE_RELAY_COUNT,
        NODE_RELAY_MAX_PULSE_MS
    );

    if (NODE_DEBUG_ENABLED)
    {
        Serial.print("[RELAY] Configured channels: ");
        Serial.println(NODE_RELAY_COUNT);
    }
}


// ============================================================
// 7. MESH INITIALISATION
// ============================================================

/*
 * Initialise the mesh router.
 *
 * The node identity and repeater setting come from Config.h.
 */
void initialiseMesh()
{
    meshRouter.begin(
        String(NODE_NAME),
        NODE_ENABLE_REPEATER
    );

    if (NODE_DEBUG_ENABLED)
    {
        Serial.println("[MESH] Router initialised");

        Serial.print("[MESH] Node name: ");
        Serial.println(NODE_NAME);

        Serial.print("[MESH] Repeater enabled: ");
        Serial.println(NODE_ENABLE_REPEATER ? "YES" : "NO");
    }
}


// ============================================================
// 8. RECEIVED PACKET PROCESSING
// ============================================================

/*
 * Decode an incoming packet and pass it to the mesh router.
 *
 * At this stage, only the new mesh protocol is accepted.
 * Legacy JSON commands will be supported in a later stage.
 *
 * No relay commands are executed here yet.
 */
void processReceivedPacket(
    const String& packet,
    int16_t rssi,
    float snr
)
{
    if (NODE_DEBUG_ENABLED)
    {
        printSeparator();

        Serial.println("[LORA RX] Packet received");

        Serial.print("[RX] Payload: ");
        Serial.println(packet);

        Serial.print("[RX] Length: ");
        Serial.println(packet.length());

        Serial.print("[RX] RSSI: ");
        Serial.println(rssi);

        Serial.print("[RX] SNR: ");
        Serial.println(snr);
    }

    // Decode the JSON packet into a mesh message.
    MeshMessage message;

    if (!meshDecodeMessage(packet, message))
    {
        if (NODE_DEBUG_ENABLED)
        {
            Serial.println("[MESH] Invalid or unsupported mesh packet");
            printSeparator();
        }

        return;
    }

    if (NODE_DEBUG_ENABLED)
    {
        Serial.print("[MESH] Message ID: ");
        Serial.println(message.id);

        Serial.print("[MESH] Origin: ");
        Serial.println(message.origin);

        Serial.print("[MESH] Sender: ");
        Serial.println(message.from);

        Serial.print("[MESH] Destination: ");
        Serial.println(message.to);

        Serial.print("[MESH] Type: ");
        Serial.println(meshMessageTypeName(message.type));
    }

    // Let the router decide whether the packet is local,
    // should be forwarded, or should be ignored.
    MeshRouteResult result = meshRouter.process(message);

    if (NODE_DEBUG_ENABLED)
    {
        Serial.print("[MESH] Duplicate: ");
        Serial.println(result.duplicate ? "YES" : "NO");

        printRouteAction(result.action);

        printSeparator();
    }

    /*
     * IMPORTANT:
     *
     * Forwarding and local command execution are deliberately
     * not performed in this first integration stage.
     *
     * The next stages will connect these routing decisions
     * to the radio transmitter and relay controller.
     */
}


// ============================================================
// 9. LORA RECEIVE HANDLER
// ============================================================

/*
 * Check whether a LoRa packet is waiting.
 *
 * The RadioDriver handles the hardware-specific receive
 * operation and provides the received RSSI and SNR.
 */
void handleRadioReceive()
{
    String receivedPacket;

    int16_t rssi = 0;
    float snr = 0.0f;

    if (radio.receive(receivedPacket, rssi, snr))
    {
        processReceivedPacket(
            receivedPacket,
            rssi,
            snr
        );
    }
}


// ============================================================
// 10. SETUP
// ============================================================

/*
 * Arduino setup function.
 *
 * Runs once when the Wio-E5 starts.
 *
 * Initialises serial output, relay hardware, mesh routing
 * and the LoRa radio.
 */
void setup()
{
    Serial.begin(NODE_SERIAL_BAUD);

    delay(500);

    Serial.println();
    Serial.println("========================================");
    Serial.println("       WIO-E5 MESH NODE");
    Serial.println("========================================");

    Serial.print("[SYSTEM] Starting node: ");
    Serial.println(NODE_NAME);

    // Initialise the configured relay channels.
    initialiseRelays();

    // Initialise the mesh router.
    initialiseMesh();

    // Initialise the LoRa radio.
    if (!initialiseRadio())
    {
        Serial.println("[SYSTEM] RADIO INITIALISATION FAILED");
        Serial.println("[SYSTEM] Node cannot receive mesh messages");

        return;
    }

    Serial.println("[SYSTEM] Node initialisation complete");
    Serial.println("[SYSTEM] Listening for LoRa packets");
    Serial.println("========================================");
}


// ============================================================
// 11. MAIN LOOP
// ============================================================

/*
 * Arduino loop function.
 *
 * Runs continuously after setup().
 *
 * The loop is deliberately kept non-blocking apart from
 * operations performed internally by the radio driver.
 */
void loop()
{
    // Maintain automatic relay switch-off timers.
    relayController.update();

    // Check for incoming LoRa packets.
    if (radio.isReady())
    {
        handleRadioReceive();
    }

    // Maintain the mesh message cache.
    meshRouter.cleanup();
}