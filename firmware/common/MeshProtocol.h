#pragma once

#pragma once

/*
 * MeshProtocol.h
 *
 * Shared message protocol for the LoRa mesh network.
 *
 * All devices use JSON messages over LoRa.
 * This file defines the message structure and the functions
 * used to encode, decode and validate messages.
 *
 * Keeping the protocol separate from the radio hardware allows
 * us to use the same mesh code on ESP32 and STM32WL devices.
 */

#include <Arduino.h>
#include <ArduinoJson.h>

// Maximum size of a JSON message transmitted over LoRa.
// Keep this within the supported payload size of our radios.
static constexpr size_t MESH_MAX_PACKET_SIZE = 240;

// Maximum number of nodes recorded in a route path.
static constexpr uint8_t MESH_MAX_PATH_LENGTH = 10;

// Maximum number of relay hops allowed for a message.
static constexpr uint8_t MESH_MAX_HOPS = 5;

// Protocol version. Increment if we introduce an incompatible format.
static constexpr uint8_t MESH_PROTOCOL_VERSION = 1;

/*
 * Message types used throughout the network.
 *
 * COMMAND:
 *   A command sent to a node, such as switching a relay.
 *
 * ACK:
 *   An acknowledgement confirming command receipt or processing.
 *
 * HEARTBEAT:
 *   A periodic message indicating that a node is alive.
 *
 * EVENT:
 *   An event reported by a node, such as a mailbox button press.
 */
enum class MeshMessageType : uint8_t {
    UNKNOWN = 0,
    COMMAND,
    ACK,
    HEARTBEAT,
    EVENT
};

/*
 * MeshMessage
 *
 * Common in-memory representation of every mesh message.
 *
 * The fields are deliberately shared between all device types.
 * Device-specific data can be included in the JSON payload.
 */
struct MeshMessage {
    uint8_t version = MESH_PROTOCOL_VERSION;

    MeshMessageType type = MeshMessageType::UNKNOWN;

    String id;
    String from;
    String origin;
    String to;

    String cmd;
    String status;

    uint8_t hops = 0;
    // Position in the route path for reverse ACK routing.
    uint8_t ackPos = 0;

    String path[MESH_MAX_PATH_LENGTH];
    uint8_t pathLength = 0;

    int32_t count = 0;
    uint32_t batteryMv = 0;

    int16_t rssi = 0;
    float snr = 0.0f;

    // Optional additional JSON data.
    JsonDocument data;
};

/*
 * Convert a message type into its JSON text representation.
 *
 * Returns:
 *   "command", "ack", "heartbeat", "event", or "unknown".
 */
const char* meshMessageTypeToString(MeshMessageType type);

/*
 * Convert a JSON text message type into the internal enum.
 *
 * Unknown or unsupported types return UNKNOWN.
 */
MeshMessageType meshMessageTypeFromString(const String& type);

/*
 * Encode a MeshMessage into a JSON string.
 *
 * The output string is transmitted directly over LoRa.
 *
 * Returns true when encoding succeeds.
 * Returns false if the message exceeds the packet limit
 * or contains invalid required fields.
 */
bool meshEncodeMessage(
    const MeshMessage& message,
    String& output
);

/*
 * Decode a JSON string received over LoRa.
 *
 * Returns true when the JSON is valid and can be interpreted
 * as a mesh message.
 *
 * Returns false when parsing or validation fails.
 */
bool meshDecodeMessage(
    const String& input,
    MeshMessage& message
);

/*
 * Perform basic structural validation of a mesh message.
 *
 * This checks required fields and basic protocol limits.
 * Destination-specific command permissions are checked elsewhere.
 */
bool meshValidateMessage(const MeshMessage& message);

/*
 * Add a node name to the message route path.
 *
 * Prevents duplicate entries and refuses to exceed the
 * configured maximum path length.
 */
bool meshAddPathNode(
    MeshMessage& message,
    const String& nodeName
);

/*
 * Check whether a node already appears in the route path.
 *
 * Used to prevent messages from circulating in loops.
 */
bool meshPathContainsNode(
    const MeshMessage& message,
    const String& nodeName
);

/*
 * Return a readable message type for logging and diagnostics.
 */
String meshMessageTypeName(MeshMessageType type);
