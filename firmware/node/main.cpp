
/*
 * main.cpp
 *
 * WIO-E5 MESH NODE APPLICATION
 *
 * Integration stage 2: Legacy packet compatibility.
 *
 * Current functionality:
 *   - Initialise the radio.
 *   - Initialise the mesh router.
 *   - Initialise configured relay channels.
 *   - Receive LoRa packets.
 *   - Decode new mesh protocol packets.
 *   - Decode legacy JSON commands.
 *   - Convert legacy commands into MeshMessage objects.
 *   - Pass valid messages to the mesh router.
 *   - Display routing decisions on Serial.
 *
 * Not implemented yet:
 *   - Relay command execution.
 *   - Actual packet forwarding and retries.
 *   - Acknowledgement generation.
 *
 * All functions are documented to make the firmware easier
 * to understand and maintain.
 */


// ============================================================
// 1. INCLUDES
// ============================================================

#include <Arduino.h>
#include <ArduinoJson.h>

#include "Config.h"
#include "RadioDriver.h"
#include "RelayController.h"

#include "../common/MeshProtocol.h"
#include "../common/MeshRouter.h"


// ============================================================
// 2. GLOBAL OBJECTS
// ============================================================

RadioDriver radio;
MeshRouter meshRouter;
RelayController relayController;


// ============================================================
// 3. LEGACY COMPATIBILITY CONFIGURATION
// ============================================================

/*
 * Older bridge packets do not contain a sender identity.
 *
 * We assign them this identity when converting them into
 * the new mesh message structure.
 *
 * New-format packets keep their own origin and sender fields.
 */
static constexpr char LEGACY_BRIDGE_NAME[] = "bridge";


// ============================================================
// 4. RADIO CONFIGURATION
// ============================================================

/*
 * Create the radio configuration from the central Config.h.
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
// 5. DEBUG FUNCTIONS
// ============================================================

/*
 * Print a separator in the Serial Monitor.
 */
void printSeparator()
{
    if (NODE_DEBUG_ENABLED)
    {
        Serial.println("----------------------------------------");
    }
}


/*
 * Print a readable routing decision.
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
// 6. RADIO INITIALISATION
// ============================================================

/*
 * Initialise the Wio-E5 LoRa radio.
 *
 * Returns true if RadioLib successfully initialises the radio.
 */
bool initialiseRadio()
{
    Serial.println("[RADIO] Initialising LoRa radio...");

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
// 7. RELAY INITIALISATION
// ============================================================

/*
 * Initialise the relay controller.
 *
 * If this node has no relay hardware, the relay controller
 * receives zero channels and must not initialise relay pins.
 */
void initialiseRelays()
{
    if (!NODE_HAS_RELAY || NODE_RELAY_COUNT == 0)
    {
        Serial.println("[RELAY] No relay hardware configured");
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
// 8. MESH INITIALISATION
// ============================================================

/*
 * Initialise the mesh router with this node's identity
 * and repeater setting.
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
// 9. LEGACY PACKET DECODER
// ============================================================

/*
 * Convert an old-format JSON command into a MeshMessage.
 *
 * Example legacy packet:
 *
 * {
 *   "to": "floor5",
 *   "id": 276,
 *   "cmd": "pulse",
 *   "relay": 1,
 *   "duration": 0.25
 * }
 *
 * The old format does not contain:
 *   - Protocol version
 *   - Message type
 *   - Sender
 *   - Origin
 *   - Hop count
 *   - Route path
 *
 * We supply these missing fields during conversion.
 *
 * The duration remains in seconds in message.data.
 * It will be converted into milliseconds when relay
 * command execution is implemented.
 *
 * Returns true when the legacy packet is valid.
 */
bool decodeLegacyPacket(
    const String& packet,
    MeshMessage& message
)
{
    JsonDocument document;

    DeserializationError error = deserializeJson(
        document,
        packet
    );

    if (error)
    {
        if (NODE_DEBUG_ENABLED)
        {
            Serial.print("[LEGACY] JSON error: ");
            Serial.println(error.c_str());
        }

        return false;
    }

    // Check that the mandatory legacy fields exist.
    JsonVariantConst idValue = document["id"];
    JsonVariantConst relayValue = document["relay"];

    if (
        document["to"].isNull() ||
        document["cmd"].isNull() ||
        idValue.isNull() ||
        relayValue.isNull()
    )
    {
        return false;
    }

    // Extract the destination and command.
    String destination = document["to"].as<String>();
    String command = document["cmd"].as<String>();

    if (destination.length() == 0 || command.length() == 0)
    {
        return false;
    }

    // Legacy relay numbers must be positive integers.
    if (!relayValue.is<int>())
    {
        return false;
    }

    int relayNumber = relayValue.as<int>();

    if (relayNumber < 1 || relayNumber > 255)
    {
        return false;
    }

    // Only the supported relay commands are accepted.
    command.toLowerCase();

    if (
        command != "pulse" &&
        command != "on" &&
        command != "off"
    )
    {
        return false;
    }

    // Pulse commands must contain a positive duration.
    JsonVariantConst durationValue = document["duration"];

    if (command == "pulse")
    {
        if (!durationValue.is<double>() &&
            !durationValue.is<float>() &&
            !durationValue.is<int>())
        {
            return false;
        }

        float durationSeconds = durationValue.as<float>();

        if (durationSeconds <= 0.0f)
        {
            return false;
        }
    }

    // Clear the message before populating it.
    message = MeshMessage();

    // Convert the legacy ID into a string.
    if (idValue.is<const char*>())
    {
        message.id = idValue.as<String>();
    }
    else
    {
        serializeJson(idValue, message.id);
    }

    if (message.id.length() == 0)
    {
        return false;
    }

    // Populate the standard mesh message fields.
    message.version = MESH_PROTOCOL_VERSION;
    message.type = MeshMessageType::COMMAND;

    message.from = LEGACY_BRIDGE_NAME;
    message.origin = LEGACY_BRIDGE_NAME;

    message.to = destination;
    message.cmd = command;

    message.hops = 0;
    message.pathLength = 0;

    // Preserve the logical relay number.
    message.data["relay"] = relayNumber;

    // Preserve the original duration in seconds.
    if (!durationValue.isNull())
    {
        message.data["duration"] =
            durationValue.as<float>();
    }

    // The converted message must pass normal mesh validation.
    if (!meshValidateMessage(message))
    {
        return false;
    }

    if (NODE_DEBUG_ENABLED)
    {
        Serial.println("[LEGACY] Legacy packet converted");

        Serial.print("[LEGACY] ID: ");
        Serial.println(message.id);

        Serial.print("[LEGACY] Destination: ");
        Serial.println(message.to);

        Serial.print("[LEGACY] Command: ");
        Serial.println(message.cmd);

        Serial.print("[LEGACY] Relay: ");
        Serial.println(relayNumber);

        if (!durationValue.isNull())
        {
            Serial.print("[LEGACY] Duration (seconds): ");
            Serial.println(durationValue.as<float>());
        }
    }

    return true;
}


// ============================================================
// 10. GENERAL PACKET DECODER
// ============================================================

/*
 * Decode an incoming radio packet.
 *
 * The new mesh protocol is always tried first.
 *
 * If that fails, the legacy JSON decoder is attempted.
 *
 * This allows old and new bridges to coexist without
 * requiring the node to know which bridge transmitted
 * the packet.
 */
bool decodeIncomingPacket(
    const String& packet,
    MeshMessage& message
)
{
    // First attempt: new mesh protocol.
    if (meshDecodeMessage(packet, message))
    {
        if (NODE_DEBUG_ENABLED)
        {
            Serial.println("[PACKET] New mesh protocol detected");
        }

        return true;
    }

    // Second attempt: legacy JSON format.
    if (NODE_DEBUG_ENABLED)
    {
        Serial.println("[PACKET] Trying legacy JSON format");
    }

    if (decodeLegacyPacket(packet, message))
    {
        return true;
    }

    if (NODE_DEBUG_ENABLED)
    {
        Serial.println("[PACKET] Unsupported or invalid packet");
    }

    return false;
}


// ============================================================
// 11. RECEIVED PACKET PROCESSING
// ============================================================

/*
 * Process a decoded radio packet.
 *
 * The mesh router determines whether the message is local,
 * should be forwarded, or should be ignored.
 *
 * Actual forwarding and relay execution are added later.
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

    // Decode either the new or legacy packet format.
    MeshMessage message;

    if (!decodeIncomingPacket(packet, message))
    {
        if (NODE_DEBUG_ENABLED)
        {
            Serial.println("[MESH] Packet could not be decoded");
            printSeparator();
        }

        return;
    }

    // Display the decoded mesh message information.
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

    // Let the mesh router decide what should happen.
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
     * The router decision is currently only displayed.
     *
     * We will connect:
     *   FORWARD              -> radio transmitter
     *   DELIVER_LOCAL        -> command manager
     *   DELIVER_AND_FORWARD -> command manager + transmitter
     *
     * in the next integration stages.
     */
}


// ============================================================
// 12. RADIO RECEIVE HANDLER
// ============================================================

/*
 * Check whether the radio has received a packet.
 *
 * The RadioDriver reads the packet and provides its RSSI
 * and SNR measurements.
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
// 13. SETUP
// ============================================================

/*
 * Arduino setup function.
 *
 * Runs once when the Wio-E5 starts.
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

    // Initialise the mesh routing engine.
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
// 14. MAIN LOOP
// ============================================================

/*
 * Arduino loop function.
 *
 * Runs continuously after setup().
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

    // Remove expired mesh cache entries.
    meshRouter.cleanup();
}
