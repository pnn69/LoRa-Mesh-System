
/*
 * MeshProtocol.cpp
 *
 * Implementation of the shared LoRa mesh message protocol.
 *
 * Messages are transmitted as plain JSON.
 * No RadioHead header or additional binary wrapper is used.
 *
 * The protocol is shared by:
 * - ESP32 TTGO T-Beam bridge
 * - Wio-E5 mesh nodes
 * - Wio-E5 mailbox
 */

#include "MeshProtocol.h"

/*
 * Convert the internal message type into the string
 * used in transmitted JSON packets.
 */
const char* meshMessageTypeToString(MeshMessageType type) {
    switch (type) {
        case MeshMessageType::COMMAND:
            return "command";

        case MeshMessageType::ACK:
            return "ack";

        case MeshMessageType::HEARTBEAT:
            return "heartbeat";

        case MeshMessageType::EVENT:
            return "event";

        default:
            return "unknown";
    }
}

/*
 * Convert the message type string received in JSON
 * into the internal message type enum.
 */
MeshMessageType meshMessageTypeFromString(const String& type) {
    if (type == "command") {
        return MeshMessageType::COMMAND;
    }

    if (type == "ack") {
        return MeshMessageType::ACK;
    }

    if (type == "heartbeat") {
        return MeshMessageType::HEARTBEAT;
    }

    if (type == "event") {
        return MeshMessageType::EVENT;
    }

    return MeshMessageType::UNKNOWN;
}

/*
 * Validate the basic structure of a mesh message.
 *
 * This is intentionally separate from JSON parsing so that
 * messages created internally can be validated too.
 *
 * ACK messages must contain a complete route and identify
 * the previous node to which the acknowledgement is sent.
 */
bool meshValidateMessage(const MeshMessage& message) {

    if (message.version != MESH_PROTOCOL_VERSION) {
        return false;
    }

    if (message.type == MeshMessageType::UNKNOWN) {
        return false;
    }

    if (message.id.isEmpty()) {
        return false;
    }

    if (message.from.isEmpty()) {
        return false;
    }

    if (message.origin.isEmpty()) {
        return false;
    }

    if (message.to.isEmpty()) {
        return false;
    }

    if (message.hops > MESH_MAX_HOPS) {
        return false;
    }

    if (message.pathLength > MESH_MAX_PATH_LENGTH) {
        return false;
    }

    /*
     * An ACK must contain at least two route entries:
     * the previous node and the node generating the ACK.
     *
     * ackPos identifies the previous node.
     * It must therefore be before the final route entry.
     */
    if (message.type == MeshMessageType::ACK) {

        if (message.pathLength < 2) {
            return false;
        }

        if (message.ackPos >= message.pathLength - 1) {
            return false;
        }
    }

    /*
     * A command must specify which operation should
     * be executed by its destination.
     */
    if (message.type == MeshMessageType::COMMAND &&
        message.cmd.isEmpty()) {
        return false;
    }

    return true;
}

/*
 * Encode a mesh message into plain JSON.
 *
 * Only fields relevant to the protocol are included.
 * Optional fields are omitted when they have no value.
 *
 * ACK packets additionally contain ack_pos, which identifies
 * the next node on the reverse route.
 *
 * The resulting JSON is checked against the maximum packet
 * size before it is returned to the calling radio driver.
 */
bool meshEncodeMessage(
    const MeshMessage& message,
    String& output
) {
    output = "";

    /*
     * Never transmit a message that fails protocol validation.
     */
    if (!meshValidateMessage(message)) {
        return false;
    }

    JsonDocument document;

    document["v"] = message.version;
    document["type"] = meshMessageTypeToString(message.type);
    document["id"] = message.id;
    document["from"] = message.from;
    document["origin"] = message.origin;
    document["to"] = message.to;
    document["hops"] = message.hops;

    /*
     * Include the reverse-route position only in ACK packets.
     */
    if (message.type == MeshMessageType::ACK) {
        document["ack_pos"] = message.ackPos;
    }

    /*
     * Add optional message fields when they contain values.
     */
    if (!message.cmd.isEmpty()) {
        document["cmd"] = message.cmd;
    }

    if (!message.status.isEmpty()) {
        document["status"] = message.status;
    }

    if (message.count != 0) {
        document["count"] = message.count;
    }

    if (message.batteryMv != 0) {
        document["battery_mv"] = message.batteryMv;
    }

    /*
     * Store the route path as a JSON array.
     */
    JsonArray path = document["path"].to<JsonArray>();

    for (uint8_t i = 0; i < message.pathLength; i++) {
        path.add(message.path[i]);
    }

    /*
     * Include application-specific JSON data when available.
     */
    if (!message.data.isNull()) {
        document["data"] = message.data;
    }

    /*
     * Check the required JSON size before serialization.
     */
    const size_t requiredSize = measureJson(document);

    if (requiredSize == 0 ||
        requiredSize > MESH_MAX_PACKET_SIZE) {
        return false;
    }

    /*
     * Convert the JSON document into the output String.
     */
    serializeJson(document, output);

    return output.length() <= MESH_MAX_PACKET_SIZE;
}

/*
 * Decode a received JSON packet into a MeshMessage.
 *
 * This function parses the shared fields and then validates
 * the resulting message before returning it to the application.
 *
 * Invalid JSON, oversized packets and incomplete ACK packets
 * are rejected.
 */
bool meshDecodeMessage(
    const String& input,
    MeshMessage& message
) {

    /*
     * Reject empty packets and packets larger than the
     * maximum supported protocol packet size.
     */
    if (input.isEmpty() ||
        input.length() > MESH_MAX_PACKET_SIZE) {
        return false;
    }

    JsonDocument document;

    /*
     * Parse the incoming JSON packet.
     */
    const DeserializationError error =
        deserializeJson(document, input);

    if (error) {
        return false;
    }

    /*
     * Reset the destination message before filling its fields.
     */
    message = MeshMessage();

    /*
     * Restore the basic protocol fields.
     */
    message.version =
        document["v"] | static_cast<uint8_t>(0);

    message.type = meshMessageTypeFromString(
        document["type"] | ""
    );

    message.id = document["id"] | "";
    message.from = document["from"] | "";
    message.origin = document["origin"] | "";
    message.to = document["to"] | "";

    /*
     * Restore optional command and status information.
     */
    message.cmd = document["cmd"] | "";
    message.status = document["status"] | "";

    /*
     * Restore hop count.
     */
    message.hops =
        document["hops"] | static_cast<uint8_t>(0);

    /*
     * Restore the reverse-route position from ACK packets.
     *
     * An ACK without ack_pos is invalid and must be rejected.
     */
    if (message.type == MeshMessageType::ACK) {

        if (!document["ack_pos"].is<uint8_t>()) {
            return false;
        }

        message.ackPos =
            document["ack_pos"].as<uint8_t>();
    }

    /*
     * Restore optional numeric information.
     */
    message.count = document["count"] | 0;
    message.batteryMv = document["battery_mv"] | 0;

    /*
     * Restore the route path.
     *
     * A packet containing too many path entries is rejected
     * rather than silently truncating the route.
     */
    JsonArrayConst path =
        document["path"].as<JsonArrayConst>();

    if (path.size() > MESH_MAX_PATH_LENGTH) {
        return false;
    }

    /*
     * Copy each route entry into the message.
     */
    for (JsonVariantConst entry : path) {

        if (!entry.is<const char*>()) {
            return false;
        }

        message.path[message.pathLength++] =
            entry.as<const char*>();
    }

    /*
     * Copy optional application-specific JSON data.
     */
    if (document["data"].is<JsonObjectConst>()) {
        message.data.set(document["data"]);
    }

    /*
     * Perform final protocol validation.
     */
    return meshValidateMessage(message);
}

/*
 * Check whether a node is already listed in the route.
 *
 * This is used by repeaters to prevent a packet from being
 * forwarded back to a node it has already visited.
 */
bool meshPathContainsNode(
    const MeshMessage& message,
    const String& nodeName
) {

    for (uint8_t i = 0; i < message.pathLength; i++) {

        if (message.path[i] == nodeName) {
            return true;
        }
    }

    return false;
}

/*
 * Append a node to the route path.
 *
 * A node may only appear once in a route.
 * The path must also remain within its configured limit.
 *
 * Returns true when the node was successfully added.
 */
bool meshAddPathNode(
    MeshMessage& message,
    const String& nodeName
) {

    if (nodeName.isEmpty()) {
        return false;
    }

    if (message.pathLength >= MESH_MAX_PATH_LENGTH) {
        return false;
    }

    if (meshPathContainsNode(message, nodeName)) {
        return false;
    }

    message.path[message.pathLength++] = nodeName;

    return true;
}

/*
 * Return the message type as a String for logging.
 */
String meshMessageTypeName(MeshMessageType type) {
    return String(meshMessageTypeToString(type));
}
