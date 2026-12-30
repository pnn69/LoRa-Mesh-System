
#pragma once

/*
 * MeshRouter.h
 *
 * Shared routing logic for the LoRa mesh network.
 *
 * This class decides what should happen to received messages:
 *
 * - Deliver messages addressed to this node.
 * - Forward messages when repeater mode is enabled.
 * - Deliver and forward broadcast messages.
 * - Route acknowledgements back along the original path.
 * - Reject invalid messages and routing loops.
 * - Prevent duplicate messages from being forwarded repeatedly.
 *
 * Actual radio transmission is handled separately by RadioDriver.
 */

#include <Arduino.h>

#include "MeshProtocol.h"
#include "MessageCache.h"

/*
 * MeshRouteAction
 *
 * Describes what the application should do with a received message.
 */
enum class MeshRouteAction : uint8_t {

    // The message is not relevant to this node.
    IGNORE,

    // Deliver the message to the local application.
    DELIVER_LOCAL,

    // Forward the message to the next node.
    FORWARD,

    // Deliver locally and also forward the message.
    DELIVER_AND_FORWARD,

    // The message is invalid or cannot be routed safely.
    REJECT
};

/*
 * MeshRouteResult
 *
 * Contains the routing decision and the message to process.
 *
 * The message may have been modified by the router:
 * - Its route path may have been extended.
 * - Its hop count may have been increased.
 * - Its sender or destination may have changed.
 * - An ACK may have been moved one position backwards.
 *
 * The duplicate flag tells the application whether this
 * message has previously been received by this node.
 */
struct MeshRouteResult {

    MeshRouteAction action = MeshRouteAction::IGNORE;

    MeshMessage message;

    bool duplicate = false;
};

/*
 * MeshRouter
 *
 * Provides the shared mesh routing functionality.
 *
 * It does not communicate with the radio hardware directly.
 * The application is responsible for transmitting messages
 * returned with the FORWARD action.
 */
class MeshRouter {

public:

    /*
     * Initialise the router.
     *
     * localNodeName:
     *     Unique name of this mesh node.
     *
     * enableRepeater:
     *     Determines whether this node may forward messages
     *     that are not addressed to itself.
     */
    void begin(
        const String& localNodeName,
        bool enableRepeater
    );

    /*
     * Process an incoming mesh message.
     *
     * Returns a MeshRouteResult describing the action
     * the application should perform.
     */
    MeshRouteResult process(const MeshMessage& incoming);

    /*
     * Remove expired message-cache entries.
     *
     * Call periodically from the application loop.
     */
    void cleanup();

    /*
     * Change repeater mode while the device is running.
     */
    void setRepeaterEnabled(bool enabled);

    /*
     * Return whether repeater mode is enabled.
     */
    bool isRepeaterEnabled() const;

    /*
     * Return this router's configured node name.
     */
    const String& getNodeName() const;

    /*
     * Return the number of occupied message-cache entries.
     */
    uint8_t getCacheSize() const;

    /*
     * Mark a message as successfully forwarded.
     *
     * IMPORTANT:
     * Call this only after the radio driver confirms that
     * transmission was successful.
     *
     * Do not call it merely because the router returned FORWARD.
     */
    void markForwarded(const MeshMessage& message);

    /*
     * Mark a locally addressed command as executed.
     *
     * This prevents duplicate commands from executing
     * the same physical action more than once.
     */
    void markExecuted(const MeshMessage& message);

    /*
     * Mark that an acknowledgement has been received.
     */
    void markAckSeen(const MeshMessage& message);

    /*
     * Provide access to the underlying message cache.
     *
     * Intended for application-level duplicate handling
     * and diagnostic information.
     */
    MessageCache& getMessageCache();

private:

    // Unique name of this mesh node.
    String nodeName;

    // Whether this node is allowed to forward messages.
    bool repeaterEnabled = false;

    // Prevent routing before begin() has been called.
    bool initialised = false;

    // Cache used for duplicate detection.
    MessageCache messageCache;

    /*
     * Process an acknowledgement.
     *
     * ACK messages travel backwards through the original
     * route using the ackPos field.
     */
    MeshRouteResult processAck(
        const MeshMessage& incoming,
        MessageCacheEntry* cacheEntry,
        bool duplicate
    );

    /*
     * Process a normal message.
     *
     * Handles commands, events, heartbeats and broadcasts.
     */
    MeshRouteResult processForwardableMessage(
        const MeshMessage& incoming,
        MessageCacheEntry* cacheEntry,
        bool duplicate
    );

    /*
     * Check whether a message is addressed to this node.
     */
    bool isAddressedToThisNode(const MeshMessage& message) const;

    /*
     * Check whether a message is a broadcast.
     *
     * Supported broadcast destinations:
     * - all
     * - broadcast
     */
    bool isBroadcastMessage(const MeshMessage& message) const;
};
