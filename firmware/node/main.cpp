
/*
 * main.cpp
 *
 * WIO-E5 MESH NODE APPLICATION
 *
 * Integration stage 5:
 *   - Radio initialisation.
 *   - Mesh routing.
 *   - Relay command execution.
 *   - Duplicate command protection.
 *   - ACK generation and reverse-route transmission.
 *   - Saved ACK retransmission.
 *   - Legacy JSON command compatibility.
 *   - Legacy heartbeat recognition.
 *   - Delayed repeater forwarding.
 *   - Forwarding retry scheduling.
 *   - Reverse ACK forwarding.
 *   - Non-blocking LED event indication.
 *
 * LED behaviour:
 *   - One short flash for any received packet.
 *   - One long flash for a packet delivered locally.
 *   - Two short flashes after a successful transmission.
 *
 * Forwarding uses ForwardQueue.
 * Radio hardware is accessed only through RadioDriver.
 */

// ============================================================
// 1. INCLUDES
// ============================================================

#include <Arduino.h>
#include <ArduinoJson.h>

#include "Config.h"
#include "RadioDriver.h"
#include "RelayController.h"
#include "LedController.h"

#include "../common/MeshProtocol.h"
#include "../common/MeshRouter.h"
#include "../common/ForwardQueue.h"


// ============================================================
// 2. GLOBAL OBJECTS
// ============================================================

RadioDriver radio;
MeshRouter meshRouter;
RelayController relayController;
ForwardQueue forwardQueue;
LedController ledController;

// ============================================================
// 3. LEGACY COMPATIBILITY
// ============================================================

/*
 * Older bridge packets do not contain a sender identity.
 * We assign this identity when converting legacy packets.
 */
static constexpr char LEGACY_BRIDGE_NAME[] = "bridge";

// ============================================================
// 3A. BRIDGE IDENTITY AND HEARTBEAT CONFIGURATION
// ============================================================

// Default bridge used until another bridge announces itself.
static String learnedBridgeName = "br1";

// Send a heartbeat every 12 hours.
static constexpr uint32_t HEARTBEAT_INTERVAL_MS =
    12UL * 60UL * 60UL * 1000UL;

// Timestamp of the last heartbeat transmission.
static uint32_t lastHeartbeatTime = 0;

// Heartbeat transmission becomes available after radio startup.
static bool heartbeatInitialised = false;
// Retry a failed heartbeat after 60 seconds.
static constexpr uint32_t HEARTBEAT_RETRY_INTERVAL_MS =
    60UL * 1000UL;

// Indicates whether the previous heartbeat transmission failed.
static bool heartbeatRetryPending = false;


// ============================================================
// 4. RADIO CONFIGURATION
// ============================================================

/*
 * Create the radio configuration from Config.h.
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
// 6A. NODE HEARTBEAT
// ============================================================

/*
 * Send a heartbeat to the currently learned bridge.
 *
 * The bridge name defaults to "br1" and can be updated
 * when this node receives an announcement from another bridge.
 */
bool sendNodeHeartbeat()
{
    if (!radio.isReady())
    {
        return false;
    }

    MeshMessage heartbeat;

    heartbeat.version = MESH_PROTOCOL_VERSION;
    heartbeat.type = MeshMessageType::HEARTBEAT;

    heartbeat.id =
        String(NODE_NAME) + "-heartbeat-" + String(millis());

    heartbeat.from = NODE_NAME;
    heartbeat.origin = NODE_NAME;
    heartbeat.to = learnedBridgeName;

    heartbeat.status = "online";
    heartbeat.count = millis() / 1000UL;

    if (!meshAddPathNode(heartbeat, String(NODE_NAME)))
    {
        Serial.println("[HEARTBEAT] Could not create route");
        return false;
    }

    String packet;

    if (!meshEncodeMessage(heartbeat, packet))
    {
        Serial.println("[HEARTBEAT] Encoding failed");
        return false;
    }

    Serial.print("[HEARTBEAT] Sending to bridge: ");
    Serial.println(learnedBridgeName);

    bool success = radio.transmit(packet);

    // Record the attempt, even if transmission fails.
    // This prevents repeated attempts on every loop iteration.
    lastHeartbeatTime = millis();
    heartbeatInitialised = true;

    if (success)
    {
        heartbeatRetryPending = false;
        Serial.println("[HEARTBEAT] Transmission successful");
    }
    else
    {
        heartbeatRetryPending = true;
        Serial.println("[HEARTBEAT] Transmission failed");
    }

    return success;
}


/*
 * Check whether a mesh event announces a bridge.
 *
 * The bridge identity comes from origin, not from:
 *   from - which may change when a repeater forwards it.
 *
 * Only an explicit bridge announcement can change the
 * currently learned bridge identity.
 */
bool handleBridgeAnnouncement(const MeshMessage& message)
{
    if (message.type != MeshMessageType::EVENT)
    {
        return false;
    }

    String role = message.data["role"] | "";
    String event = message.data["event"] | "";

    if (role != "bridge" || event != "bridge_announce")
    {
        return false;
    }

    if (
        message.origin.isEmpty() ||
        message.to != "all"
    )
    {
        return false;
    }

    learnedBridgeName = message.origin;

    Serial.print("[BRIDGE] Bridge identity learned: ");
    Serial.println(learnedBridgeName);

    return true;
}


// ============================================================
// 7. RELAY INITIALISATION
// ============================================================

/*
 * Initialise the configured relay channels.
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
 * and repeater configuration.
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
// 9. FORWARDING QUEUE INITIALISATION
// ============================================================

/*
 * Initialise the forwarding queue.
 *
 * randomSeed() is used to vary the initial forwarding delay.
 * The delay itself is selected whenever a message is queued.
 */
void initialiseForwardQueue()
{
    forwardQueue.begin();

    randomSeed(static_cast<unsigned long>(micros()));

    if (NODE_DEBUG_ENABLED)
    {
        Serial.println("[FORWARD] Forwarding queue initialised");

        Serial.print("[FORWARD] Queue capacity: ");
        Serial.println(FORWARD_QUEUE_CAPACITY);

        Serial.print("[FORWARD] Initial delay: ");
        Serial.print(FORWARD_MIN_DELAY_MS);
        Serial.print("-");
        Serial.print(FORWARD_MAX_DELAY_MS);
        Serial.println(" ms");

        Serial.print("[FORWARD] Retry interval: ");
        Serial.print(FORWARD_RETRY_INTERVAL_MS);
        Serial.println(" ms");
    }
}


// ============================================================
// 10. LEGACY PACKET DECODER
// ============================================================

/*
 * Convert an older JSON command into a MeshMessage.
 *
 * Example:
 *
 * {
 *   "to": "floor5",
 *   "id": 276,
 *   "cmd": "pulse",
 *   "relay": 1,
 *   "duration": 0.25
 * }
 *
 * Legacy duration is expressed in seconds.
 *
 * If a legacy packet already contains a route, preserve it.
 * Otherwise, start its route with the legacy bridge identity.
 */
bool decodeLegacyPacket(
    const String& packet,
    MeshMessage& message
)
{
    JsonDocument document;

    DeserializationError error =
        deserializeJson(document, packet);

    if (error)
    {
        if (NODE_DEBUG_ENABLED)
        {
            Serial.print("[LEGACY] JSON error: ");
            Serial.println(error.c_str());
        }

        return false;
    }

    JsonVariantConst idValue = document["id"];
    JsonVariantConst relayValue = document["relay"];
    JsonVariantConst durationValue = document["duration"];

    if (
        document["to"].isNull() ||
        document["cmd"].isNull() ||
        idValue.isNull() ||
        relayValue.isNull()
    )
    {
        return false;
    }

    String destination = document["to"].as<String>();
    String command = document["cmd"].as<String>();

    if (destination.isEmpty() || command.isEmpty())
    {
        return false;
    }

    if (!relayValue.is<int>())
    {
        return false;
    }

    int relayNumber = relayValue.as<int>();

    if (relayNumber < 1 || relayNumber > 255)
    {
        return false;
    }

    command.toLowerCase();

    if (
        command != "pulse" &&
        command != "on" &&
        command != "off"
    )
    {
        return false;
    }

    float durationSeconds = 0.0f;

    if (command == "pulse")
    {
        if (
            !durationValue.is<double>() &&
            !durationValue.is<float>() &&
            !durationValue.is<int>()
        )
        {
            return false;
        }

        durationSeconds = durationValue.as<float>();

        if (
            !isfinite(durationSeconds) ||
            durationSeconds < 0.1f
        )
        {
            return false;
        }
    }

    message = MeshMessage();

    if (idValue.is<const char*>())
    {
        message.id = idValue.as<String>();
    }
    else
    {
        serializeJson(idValue, message.id);
    }

    if (message.id.isEmpty())
    {
        return false;
    }

    message.version = MESH_PROTOCOL_VERSION;
    message.type = MeshMessageType::COMMAND;

    message.from = LEGACY_BRIDGE_NAME;
    message.origin = LEGACY_BRIDGE_NAME;

    message.to = destination;
    message.cmd = command;

    message.hops = document["hops"] | 0;

    /*
     * Preserve an existing legacy route if supplied.
     */
    JsonArrayConst path = document["path"].as<JsonArrayConst>();

    for (JsonVariantConst item : path)
    {
        if (message.pathLength >= MESH_MAX_PATH_LENGTH)
        {
            return false;
        }

        if (!item.is<const char*>())
        {
            return false;
        }

        message.path[message.pathLength++] =
            item.as<String>();
    }

    /*
     * A direct legacy command starts at the legacy bridge.
     */
    if (message.pathLength == 0)
    {
        if (!meshAddPathNode(message, message.origin))
        {
            return false;
        }
    }

    message.data["relay"] = relayNumber;

    if (command == "pulse")
    {
        message.data["duration"] = durationSeconds;
    }

    if (!meshValidateMessage(message))
    {
        return false;
    }

    if (NODE_DEBUG_ENABLED)
    {
        Serial.println("[LEGACY] Legacy packet converted");

        Serial.print("[LEGACY] ID: ");
        Serial.println(message.id);

        Serial.print("[LEGACY] Origin: ");
        Serial.println(message.origin);

        Serial.print("[LEGACY] Destination: ");
        Serial.println(message.to);

        Serial.print("[LEGACY] Command: ");
        Serial.println(message.cmd);

        Serial.print("[LEGACY] Relay: ");
        Serial.println(relayNumber);

        if (command == "pulse")
        {
            Serial.print("[LEGACY] Duration (seconds): ");
            Serial.println(durationSeconds);
        }
    }

    return true;
}


// ============================================================
// 11. LEGACY HEARTBEAT RECOGNITION
// ============================================================

/*
 * Recognise heartbeat packets from older firmware.
 *
 * New mesh heartbeat packets contain a protocol version
 * ("v") and must be handled by the normal mesh decoder.
 *
 * Legacy heartbeats are informational packets, not commands.
 */
bool handleLegacyHeartbeat(const String& packet)
{
    JsonDocument document;

    DeserializationError error =
        deserializeJson(document, packet);

    if (error)
    {
        return false;
    }

    /*
     * Do not intercept new mesh protocol packets.
     * They must continue to decodeIncomingPacket().
     */
    if (!document["v"].isNull())
    {
        return false;
    }

    String packetType = document["type"] | "";
    packetType.toLowerCase();

    if (packetType != "heartbeat")
    {
        return false;
    }

    String nodeName = document["node"] | "unknown";
    String status = document["status"] | "unknown";

    if (NODE_DEBUG_ENABLED)
    {
        Serial.println("[HEARTBEAT] Legacy heartbeat received");

        Serial.print("[HEARTBEAT] Node: ");
        Serial.println(nodeName);

        Serial.print("[HEARTBEAT] Status: ");
        Serial.println(status);
    }

    return true;
}



// ============================================================
// 12. GENERAL PACKET DECODER
// ============================================================

/*
 * Try the new mesh format first.
 * If that fails, try the older JSON command format.
 */
bool decodeIncomingPacket(
    const String& packet,
    MeshMessage& message
)
{
    if (meshDecodeMessage(packet, message))
    {
        if (NODE_DEBUG_ENABLED)
        {
            Serial.println("[PACKET] New mesh protocol detected");
        }

        return true;
    }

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
// 13. ACK TRANSMISSION
// ============================================================

/*
 * Construct and transmit an ACK for a locally processed
 * command.
 *
 * The ACK uses the original command's route in reverse.
 * Its destination is learned from the command route.
 *
 * An ACK is saved in the command's cache entry before
 * transmission, so it can be resent if necessary.
 */
bool createAndSendAck(
    const MeshMessage& command,
    const String& status
)
{
    if (command.pathLength < 2)
    {
        Serial.println("[ACK] Cannot ACK: route is too short");
        return false;
    }

    MeshMessage ack;

    ack.version = MESH_PROTOCOL_VERSION;
    ack.type = MeshMessageType::ACK;

    ack.id = command.id;
    ack.origin = command.origin;

    ack.from = NODE_NAME;

    /*
     * The previous hop is the next destination for this ACK.
     */
    ack.ackPos = command.pathLength - 2;
    ack.to = command.path[ack.ackPos];

    ack.status = status;

    ack.hops = command.hops;
    ack.pathLength = command.pathLength;

    for (uint8_t i = 0; i < command.pathLength; i++)
    {
        ack.path[i] = command.path[i];
    }

    if (!meshValidateMessage(ack))
    {
        Serial.println("[ACK] ACK validation failed");
        return false;
    }

    String ackPacket;

    if (!meshEncodeMessage(ack, ackPacket))
    {
        Serial.println("[ACK] ACK encoding failed");
        return false;
    }

    /*
     * Save the ACK against the original COMMAND cache entry.
     */
    MessageCacheEntry* commandEntry =
        meshRouter.getMessageCache().find(
            command.id,
            command.origin,
            MeshMessageType::COMMAND
        );

    if (commandEntry != nullptr)
    {
        meshRouter.getMessageCache().saveAck(
            commandEntry,
            ackPacket
        );
    }

    if (NODE_DEBUG_ENABLED)
    {
        Serial.print("[ACK] Sending ");
        Serial.print(status);
        Serial.print(" ACK to ");
        Serial.println(ack.to);
    }

    bool success = radio.transmit(ackPacket);

    if (success)
    {
        ledController.transmitted();
        Serial.println("[ACK] Transmission successful");
    }
    else
    {
        Serial.println("[ACK] Transmission failed");
    }

    return success;
}


/*
 * Resend the previously saved ACK for a duplicate command.
 *
 * The saved packet preserves the original route and ACK
 * destination.
 */
bool resendSavedAck(
    MessageCacheEntry* commandEntry
)
{
    if (commandEntry == nullptr)
    {
        return false;
    }

    String savedPacket;

    if (!meshRouter.getMessageCache().getSavedAck(
        commandEntry,
        savedPacket
    ))
    {
        Serial.println("[ACK] No saved ACK available");
        return false;
    }

    if (NODE_DEBUG_ENABLED)
    {
        Serial.println("[ACK] Resending saved acknowledgement");
    }

    bool success = radio.transmit(savedPacket);

    if (success)
    {
        ledController.transmitted();
        Serial.println("[ACK] Saved ACK transmitted");
    }
    else
    {
        Serial.println("[ACK] Saved ACK transmission failed");
    }

    return success;
}


// ============================================================
// 14. RELAY COMMAND EXECUTION
// ============================================================

/*
 * Execute a validated command on the requested logical
 * relay channel.
 *
 * Supported commands:
 *   pulse - activate for a duration in seconds.
 *   on    - activate, with the controller's safety timeout.
 *   off   - deactivate immediately.
 *
 * Returns true when the relay controller accepts the action.
 */
bool executeRelayCommand(const MeshMessage& message)
{
    if (!NODE_HAS_RELAY || NODE_RELAY_COUNT == 0)
    {
        Serial.println("[RELAY] Command rejected: no relay configured");
        return false;
    }

    JsonVariantConst relayValue = message.data["relay"];

    if (!relayValue.is<int>())
    {
        Serial.println("[RELAY] Command rejected: invalid relay number");
        return false;
    }

    int relayNumber = relayValue.as<int>();

    if (relayNumber < 1 || relayNumber > 255)
    {
        Serial.println("[RELAY] Command rejected: relay number out of range");
        return false;
    }

    if (!relayController.hasRelay(relayNumber))
    {
        Serial.println("[RELAY] Command rejected: relay not available");
        return false;
    }

    String command = message.cmd;
    command.toLowerCase();

    bool accepted = false;

    if (command == "pulse")
    {
        JsonVariantConst durationValue =
            message.data["duration"];

        if (
            !durationValue.is<double>() &&
            !durationValue.is<float>() &&
            !durationValue.is<int>()
        )
        {
            Serial.println("[RELAY] Invalid pulse duration");
            return false;
        }

        float durationSeconds = durationValue.as<float>();

        if (
            !isfinite(durationSeconds) ||
            durationSeconds < 0.1f
        )
        {
            Serial.println("[RELAY] Pulse duration must be at least 0.1 seconds");
            return false;
        }

        /*
         * Convert seconds to milliseconds.
         * Clamp the value to the configured safety limit.
         */
        double durationMs =
            static_cast<double>(durationSeconds) * 1000.0;

        uint32_t maximumMs =
            relayController.getMaximumActivationMs();

        if (durationMs > maximumMs)
        {
            durationMs = maximumMs;
        }

        accepted = relayController.pulse(
            relayNumber,
            static_cast<uint32_t>(durationMs)
        );
    }
    else if (command == "on")
    {
        accepted = relayController.setOn(relayNumber);
    }
    else if (command == "off")
    {
        accepted = relayController.setOff(relayNumber);
    }
    else
    {
        Serial.println("[RELAY] Unsupported command");
        return false;
    }

    if (accepted)
    {
        Serial.print("[RELAY] Command accepted: ");
        Serial.print(command);
        Serial.print(" relay ");
        Serial.println(relayNumber);
    }
    else
    {
        Serial.println("[RELAY] Relay controller rejected command");
    }

    return accepted;
}


// ============================================================
// 15. LOCAL COMMAND PROCESSING
// ============================================================

/*
 * Process a command addressed to this node.
 *
 * The cache is checked before operating the relay.
 * An already-executed command is never executed again.
 * Instead, its saved ACK is retransmitted.
 */
void processLocalCommand(
    const MeshMessage& command
)
{
    MessageCacheEntry* entry =
        meshRouter.getMessageCache().find(
            command.id,
            command.origin,
            MeshMessageType::COMMAND
        );

    if (entry == nullptr)
    {
        Serial.println("[COMMAND] Cache entry missing");
        return;
    }

    /*
     * Duplicate command: do not operate the relay again.
     */
    if (entry->executed)
    {
        Serial.println("[COMMAND] Duplicate already executed");

        resendSavedAck(entry);
        return;
    }

    /*
     * Execute the relay action.
     */
    bool accepted = executeRelayCommand(command);

    /*
     * Mark the command as executed before transmitting
     * the ACK. This prevents a repeated radio packet from
     * operating the relay twice if ACK transmission fails.
     */
    meshRouter.markExecuted(command);

    /*
     * Send either an accepted or rejected acknowledgement.
     */
    createAndSendAck(
        command,
        accepted ? "accepted" : "rejected"
    );
}


// ============================================================
// 16. FORWARDING QUEUE MANAGEMENT
// ============================================================

/*
 * Add a routed message to the forwarding queue.
 *
 * The router has already updated the message route and
 * sender identity. We encode that updated message here.
 *
 * The initial delay is random to reduce the chance that
 * multiple repeaters transmit simultaneously.
 */
bool queueForwardingMessage(const MeshMessage& message)
{
    String encodedPacket;

    if (!meshEncodeMessage(message, encodedPacket))
    {
        Serial.println("[FORWARD] Could not encode forwarded message");
        return false;
    }

    uint16_t delayMs = static_cast<uint16_t>(
        random(
            FORWARD_MIN_DELAY_MS,
            FORWARD_MAX_DELAY_MS + 1
        )
    );

    bool queued = forwardQueue.enqueue(
        message,
        encodedPacket,
        delayMs,
        millis()
    );

    if (queued)
    {
        if (NODE_DEBUG_ENABLED)
        {
            Serial.print("[FORWARD] Queued message ID ");
            Serial.print(message.id);

            Serial.print(" with delay ");
            Serial.print(delayMs);

            Serial.println(" ms");

            Serial.print("[FORWARD] Queue size: ");
            Serial.println(forwardQueue.size());
        }
    }
    else if (NODE_DEBUG_ENABLED)
    {
        Serial.print("[FORWARD] Message not queued: ");

        if (forwardQueue.size() >= FORWARD_QUEUE_CAPACITY)
        {
            Serial.println("queue full");
        }
        else
        {
            Serial.println("duplicate or invalid message");
        }
    }

    return queued;
}


/*
 * Attempt to transmit one due forwarding queue entry.
 *
 * On success:
 *   - Remove the message from the queue.
 *   - Mark it as forwarded in MeshRouter.
 *
 * On failure:
 *   - Keep the message in the queue.
 *   - Retry after FORWARD_RETRY_INTERVAL_MS.
 *
 * The router is only told that a message was forwarded
 * after RadioDriver confirms successful transmission.
 */
void processForwardQueue()
{
    MeshMessage message;
    String encodedPacket;

    if (!forwardQueue.getNextDue(
        message,
        encodedPacket,
        millis()
    ))
    {
        return;
    }

    if (NODE_DEBUG_ENABLED)
    {
        Serial.print("[FORWARD] Transmitting message ID ");
        Serial.println(message.id);

        Serial.print("[FORWARD] Destination: ");
        Serial.println(message.to);

        Serial.print("[FORWARD] Type: ");
        Serial.println(meshMessageTypeName(message.type));
    }

    bool success = radio.transmit(encodedPacket);

    forwardQueue.completeAttempt(
        message,
        success,
        millis()
    );

    if (success)
    {
        ledController.transmitted();

        /*
         * Prevent future copies of this message from
         * being forwarded again by this node.
         */
        meshRouter.markForwarded(message);

        if (NODE_DEBUG_ENABLED)
        {
            Serial.print("[FORWARD] Transmission successful: ");
            Serial.println(message.id);

            Serial.print("[FORWARD] Remaining queue size: ");
            Serial.println(forwardQueue.size());
        }
    }
    else
    {
        if (NODE_DEBUG_ENABLED)
        {
            Serial.print("[FORWARD] Transmission failed: ");
            Serial.println(message.id);

            Serial.print("[FORWARD] Retry scheduled in ");
            Serial.print(FORWARD_RETRY_INTERVAL_MS);
            Serial.println(" ms");
        }
    }
}



// ============================================================
// 17. RECEIVED PACKET PROCESSING
// ============================================================

/*
 * Process an incoming radio packet.
 *
 * The mesh router determines whether the message should
 * be delivered locally, forwarded, or both.
 *
 * COMMAND messages can operate local relays.
 * ACK messages are routed in reverse using ackPos.
 * Other forwardable messages use the same forwarding queue.
 *
 * LED behaviour:
 *   - New locally delivered packet: long flash.
 *   - New non-local packet: short flash.
 *   - Duplicate packet: no RX flash.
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

    // Older heartbeat packets are informational.
    if (handleLegacyHeartbeat(packet))
    {
        ledController.receivedOther();
        printSeparator();
        return;
    }

    MeshMessage message;

    if (!decodeIncomingPacket(packet, message))
    {
        ledController.receivedOther();

        Serial.println("[MESH] Packet could not be decoded");
        printSeparator();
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

    // Process the packet through the mesh router.
    MeshRouteResult result = meshRouter.process(message);

    // Print routing information.
    if (NODE_DEBUG_ENABLED)
    {
        Serial.print("[MESH] Duplicate: ");
        Serial.println(result.duplicate ? "YES" : "NO");

        printRouteAction(result.action);
    }

    // Only new packets generate an RX LED event.
    if (!result.duplicate)
    {
        if (
            result.action == MeshRouteAction::DELIVER_LOCAL ||
            result.action == MeshRouteAction::DELIVER_AND_FORWARD
        )
        {
            ledController.receivedLocal();
        }
        else if (
            result.action == MeshRouteAction::FORWARD
        )
        {
            ledController.receivedOther();
        }
    }

    // Reject invalid messages.
    if (result.action == MeshRouteAction::REJECT)
    {
        Serial.println("[MESH] Router rejected the message");
        printSeparator();
        return;
    }

    // Ignore messages that do not concern this node.
    if (result.action == MeshRouteAction::IGNORE)
    {
        printSeparator();
        return;
    }


    // Learn the bridge identity from an accepted announcement.
    if (
        !result.duplicate &&
        (
            result.action == MeshRouteAction::DELIVER_LOCAL ||
            result.action == MeshRouteAction::DELIVER_AND_FORWARD
        )
    )
    {
        handleBridgeAnnouncement(result.message);
    }

    

    // Handle a new mesh heartbeat delivered to this node.
    if (
        result.message.type == MeshMessageType::HEARTBEAT &&
        result.action == MeshRouteAction::DELIVER_LOCAL
    )
    {
        if (NODE_DEBUG_ENABLED)
        {
            Serial.println("[HEARTBEAT] Mesh heartbeat received");

            Serial.print("[HEARTBEAT] Node: ");
            Serial.println(result.message.origin);

            Serial.print("[HEARTBEAT] Status: ");
            Serial.println(result.message.status);

            Serial.print("[HEARTBEAT] Uptime: ");
            Serial.print(result.message.count);
            Serial.println(" seconds");
        }

        printSeparator();
        return;
    }


    // Handle an ACK that has reached its destination.
    if (
        result.message.type == MeshMessageType::ACK &&
        result.action == MeshRouteAction::DELIVER_LOCAL
    )
    {
        if (NODE_DEBUG_ENABLED)
        {
            Serial.print("[ACK] ACK reached its destination. Status: ");
            Serial.println(result.message.status);
        }

        printSeparator();
        return;
    }

    // Execute a command delivered to this node.
    if (
        result.message.type == MeshMessageType::COMMAND &&
        (
            result.action == MeshRouteAction::DELIVER_LOCAL ||
            result.action == MeshRouteAction::DELIVER_AND_FORWARD
        )
    )
    {
        processLocalCommand(result.message);
    }

    // Queue messages that need forwarding.
    if (
        result.action == MeshRouteAction::FORWARD ||
        result.action == MeshRouteAction::DELIVER_AND_FORWARD
    )
    {
        queueForwardingMessage(result.message);
    }

    printSeparator();
}



// ============================================================
// 18. RADIO RECEIVE HANDLER
// ============================================================

/*
 * Check whether the radio has received a packet.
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
// 19. SETUP
// ============================================================


/*
 * Arduino setup function.
 * Runs once when the Wio-E5 starts.
 */

void setup()
{
    Serial.begin(NODE_SERIAL_BAUD);
    delay(1000);

    Serial.println();
    Serial.println("========================================");
    Serial.println("       WIO-E5 MESH NODE");
    Serial.println("========================================");

    Serial.print("[SYSTEM] Starting node: ");
    Serial.println(NODE_NAME);

    ledController.begin(
        NODE_LED_PIN,
        NODE_LED_ACTIVE_HIGH
    );

    initialiseRelays();
    initialiseMesh();
    initialiseForwardQueue();

    if (!initialiseRadio())
    {
        Serial.println("[SYSTEM] RADIO INITIALISATION FAILED");
        Serial.println("[SYSTEM] Node cannot receive mesh messages");
        return;
    }

    Serial.println("[SYSTEM] Node initialisation complete");
    Serial.println("[SYSTEM] Listening for LoRa packets");

    // Send the first heartbeat immediately after startup.
    sendNodeHeartbeat();
}




// ============================================================
// 20. MAIN LOOP
// ============================================================

/*
 * Arduino loop function.
 * Runs continuously after setup().
 *
 * Each pass:
 *   1. Updates the LED pattern without blocking.
 *   2. Updates relay safety timers.
 *   3. Checks for received radio packets.
 *   4. Processes one due forwarding transmission.
 *   5. Cleans up expired mesh cache entries.
 */

 void loop()
{
    /*
     * Advance any active LED pattern.
     * This does not use delay() and does not block the loop.
     */
    ledController.update();

    relayController.update();

    if (radio.isReady())
    {
        handleRadioReceive();
    }

    /*
     * Process at most one forwarding transmission per loop.
     * This keeps the queue processing predictable.
     */
    if (radio.isReady())
    {
        processForwardQueue();
    }
    /*
     * Send a heartbeat every 12 hours.
     * If transmission fails, retry after 60 seconds.
     */
    uint32_t heartbeatInterval = heartbeatRetryPending
        ? HEARTBEAT_RETRY_INTERVAL_MS
        : HEARTBEAT_INTERVAL_MS;

    if (
        radio.isReady() &&
        heartbeatInitialised &&
        millis() - lastHeartbeatTime >= heartbeatInterval
    )
    {
        sendNodeHeartbeat();
    }

    meshRouter.cleanup();

    /*
     * Update again so newly queued LED events can start
     * without waiting for another complete loop iteration.
     */
    ledController.update();
}
