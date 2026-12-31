
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

/*
 * Shared mesh protocol configuration.
 */
static constexpr size_t MESH_MAX_PACKET_SIZE = 240;
static constexpr uint8_t MESH_MAX_PATH_LENGTH = 10;
static constexpr uint8_t MESH_MAX_HOPS = 5;
static constexpr uint8_t MESH_PROTOCOL_VERSION = 1;

/*
 * Types of messages supported by the mesh protocol.
 */
enum class MeshMessageType : uint8_t {
    UNKNOWN = 0,
    COMMAND,
    ACK,
    HEARTBEAT,
    EVENT
};

/*
 * Complete mesh message structure.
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

    /*
     * Position used for reverse ACK routing.
     */
    uint8_t ackPos = 0;

    /*
     * Route followed by this message.
     */
    String path[MESH_MAX_PATH_LENGTH];

    uint8_t pathLength = 0;

    int32_t count = 0;
    uint32_t batteryMv = 0;

    int16_t rssi = 0;
    float snr = 0.0f;

    /*
     * Application-specific JSON data.
     */
    JsonDocument data;
};

/*
 * Convert message types to and from protocol strings.
 */
const char* meshMessageTypeToString(MeshMessageType type);

MeshMessageType meshMessageTypeFromString(
    const String& type
);

String meshMessageTypeName(MeshMessageType type);

/*
 * Encode and decode mesh messages.
 */
bool meshEncodeMessage(
    const MeshMessage& message,
    String& output
);

bool meshDecodeMessage(
    const String& input,
    MeshMessage& message
);

/*
 * Validate a message before processing or transmission.
 */
bool meshValidateMessage(
    const MeshMessage& message
);

/*
 * Route path helpers.
 */
bool meshAddPathNode(
    MeshMessage& message,
    const String& nodeName
);

bool meshPathContainsNode(
    const MeshMessage& message,
    const String& nodeName
);
