
/*
 * MeshRouter.cpp
 *
 * Implementation of the shared LoRa mesh router.
 *
 * Routing is deliberately separated from radio hardware.
 * This allows the same routing code to be used by:
 *
 * - ESP32 TTGO T-Beam bridge
 * - Wio-E5 mesh nodes
 * - Wio-E5 mailbox
 *
 * The router decides what should happen to a message.
 * The application and radio driver perform the actual transmission.
 */

#include "MeshRouter.h"

/*
 * Initialise the mesh router.
 *
 * The node name must be unique within the mesh network.
 *
 * Repeater mode is configured independently of relay hardware.
 * A node can therefore forward messages without having a relay.
 */
void MeshRouter::begin(
    const String& localNodeName,
    bool enableRepeater
) {

    nodeName = localNodeName;

    repeaterEnabled = enableRepeater;

    /*
     * Clear the message cache.
     *
     * Previous message state is not assumed after a restart.
     */
    messageCache.begin();

    /*
     * The router is only usable when a valid node name
     * has been supplied.
     */
    initialised = !nodeName.isEmpty();
}

/*
 * Process an incoming mesh message.
 *
 * This is the main entry point of the routing system.
 *
 * Processing order:
 *
 * 1. Check that the router has been initialised.
 * 2. Validate the incoming message.
 * 3. Find or create its cache entry.
 * 4. Detect whether the message is a duplicate.
 * 5. Process ACK messages separately.
 * 6. Process all other message types normally.
 */
MeshRouteResult MeshRouter::process(
    const MeshMessage& incoming
) {

    MeshRouteResult result;

    /*
     * Do not process messages before initialisation.
     */
    if (!initialised) {
        result.action = MeshRouteAction::REJECT;
        return result;
    }

    /*
     * Reject messages that do not conform to the protocol.
     */
    if (!meshValidateMessage(incoming)) {
        result.action = MeshRouteAction::REJECT;
        return result;
    }

    /*
     * Find the message in the duplicate cache.
     *
     * If it does not exist, a new cache entry is created.
     */
    MessageCacheEntry* cacheEntry =
        messageCache.find(
            incoming.id,
            incoming.origin,
            incoming.type
        );

    const bool duplicate = (cacheEntry != nullptr);

    /*
     * Create an entry for a new message.
     *
     * If the cache cannot provide an entry, reject the message.
     */
    if (cacheEntry == nullptr) {

        cacheEntry = messageCache.add(
            incoming.id,
            incoming.origin,
            incoming.type
        );
    }

    if (cacheEntry == nullptr) {
        result.action = MeshRouteAction::REJECT;
        return result;
    }

    result.duplicate = duplicate;

    /*
     * ACK packets use the recorded route in reverse.
     * They must not be handled as normal forward messages.
     */
    if (incoming.type == MeshMessageType::ACK) {

        return processAck(
            incoming,
            cacheEntry,
            duplicate
        );
    }

    /*
     * Process commands, events, heartbeats and broadcasts.
     */
    return processForwardableMessage(
        incoming,
        cacheEntry,
        duplicate
    );
}

/*
 * Process an acknowledgement.
 *
 * ACK messages travel backwards along the route recorded
 * by the original command.
 *
 * Example original route:
 *
 * bridge -> nodeA -> nodeB -> nodeC
 *
 * nodeC creates an ACK addressed to nodeB.
 *
 * The ACK then travels:
 *
 * nodeC -> nodeB -> nodeA -> bridge
 *
 * ackPos identifies the next node that should receive
 * the acknowledgement.
 */
MeshRouteResult MeshRouter::processAck(
    const MeshMessage& incoming,
    MessageCacheEntry* cacheEntry,
    bool duplicate
) {

    MeshRouteResult result;

    result.message = incoming;
    result.duplicate = duplicate;

    /*
     * The ACK must point to a valid node in its route.
     */
    if (incoming.pathLength < 2 ||
        incoming.ackPos >= incoming.pathLength - 1) {

        result.action = MeshRouteAction::REJECT;
        return result;
    }

    /*
     * Only process the ACK if it is addressed to this node.
     *
     * Other nodes may hear the same radio transmission.
     * They must not interfere with its reverse routing.
     */
    if (incoming.path[incoming.ackPos] != nodeName) {

        result.action = MeshRouteAction::IGNORE;
        return result;
    }

    /*
     * Verify that the sender is the node immediately after
     * this node in the original route.
     *
     * This prevents an ACK with an inconsistent route
     * from being forwarded.
     */
    if (incoming.from != incoming.path[incoming.ackPos + 1]) {

        result.action = MeshRouteAction::REJECT;
        return result;
    }

    /*
     * If this ACK was already forwarded successfully,
     * do not forward it again.
     *
     * If an earlier radio transmission failed, forwarded
     * remains false and the ACK can be retried.
     */
    if (duplicate && cacheEntry->forwarded) {

        result.action = MeshRouteAction::IGNORE;
        return result;
    }

    /*
     * The ACK has reached the original route's first node.
     *
     * For example, this is normally the bridge.
     */
    if (incoming.ackPos == 0) {

        result.action = MeshRouteAction::DELIVER_LOCAL;
        return result;
    }

    /*
     * Move the ACK one position backwards along the route.
     */
    result.message.ackPos--;

    /*
     * Address the ACK to the previous node.
     */
    result.message.to =
        result.message.path[result.message.ackPos];

    /*
     * Update the sender field to identify this forwarding node.
     */
    result.message.from = nodeName;

    /*
     * Return the modified ACK to the application.
     *
     * The application must transmit it and then call
     * markForwarded() only after successful transmission.
     */
    result.action = MeshRouteAction::FORWARD;

    return result;
}

/*
 * Process a normal mesh message.
 *
 * This handles messages that travel towards their destination.
 *
 * It also handles broadcasts, which may need to be delivered
 * locally and forwarded to other nodes.
 */
MeshRouteResult MeshRouter::processForwardableMessage(
    const MeshMessage& incoming,
    MessageCacheEntry* cacheEntry,
    bool duplicate
) {

    MeshRouteResult result;

    result.message = incoming;
    result.duplicate = duplicate;

    const bool addressedLocally =
        isAddressedToThisNode(incoming);

    const bool broadcast =
        isBroadcastMessage(incoming);

    /*
     * Handle messages addressed to this node or broadcast
     * messages that should be delivered locally.
     */
    if (addressedLocally || broadcast) {

        /*
         * A node must not process the same route twice.
         * This also protects against packets that return
         * to a node they have already visited.
         */
        if (meshPathContainsNode(incoming, nodeName)) {

            result.action = MeshRouteAction::REJECT;
            return result;
        }

        /*
         * Add this node to the route path.
         *
         * The completed path is useful when generating an ACK.
         */
        if (!meshAddPathNode(result.message, nodeName)) {

            result.action = MeshRouteAction::REJECT;
            return result;
        }

        /*
         * A normal addressed message is delivered locally.
         *
         * The application must inspect result.duplicate and
         * the cache entry's executed flag before executing
         * a physical command.
         */
        if (addressedLocally && !broadcast) {

            result.action = MeshRouteAction::DELIVER_LOCAL;
            return result;
        }

        /*
         * A broadcast is delivered locally even when
         * repeater mode is disabled.
         */
        if (!repeaterEnabled) {

            result.action = MeshRouteAction::DELIVER_LOCAL;
            return result;
        }

        /*
         * A broadcast can be both delivered and forwarded.
         *
         * If it has already been forwarded successfully,
         * deliver the duplicate locally but do not forward it
         * again.
         */
        if (duplicate && cacheEntry->forwarded) {

            result.action = MeshRouteAction::DELIVER_LOCAL;
            return result;
        }

        /*
         * Check the hop limit before forwarding.
         */
        if (result.message.hops >= MESH_MAX_HOPS) {

            result.action = MeshRouteAction::DELIVER_LOCAL;
            return result;
        }

        /*
         * Update the hop count and sender before forwarding.
         */
        result.message.hops++;
        result.message.from = nodeName;

        result.action = MeshRouteAction::DELIVER_AND_FORWARD;

        return result;
    }

    /*
     * The message is not addressed to this node.
     *
     * If repeater mode is disabled, there is nothing to do.
     */
    if (!repeaterEnabled) {

        result.action = MeshRouteAction::IGNORE;
        return result;
    }

    /*
     * A message must not be forwarded to a node that
     * already appears in its route path.
     */
    if (meshPathContainsNode(incoming, nodeName)) {

        result.action = MeshRouteAction::REJECT;
        return result;
    }

    /*
     * Check whether the message has already reached
     * the maximum permitted number of hops.
     */
    if (incoming.hops >= MESH_MAX_HOPS) {

        result.action = MeshRouteAction::REJECT;
        return result;
    }

    /*
     * Do not forward a message that has already been
     * successfully forwarded by this node.
     *
     * A previous failed transmission does not set this flag,
     * so the message remains eligible for another attempt.
     */
    if (duplicate && cacheEntry->forwarded) {

        result.action = MeshRouteAction::IGNORE;
        return result;
    }

    /*
     * Add this repeater to the route path.
     */
    if (!meshAddPathNode(result.message, nodeName)) {

        result.action = MeshRouteAction::REJECT;
        return result;
    }

    /*
     * Update the hop count.
     */
    result.message.hops++;

    /*
     * Update the sender field.
     */
    result.message.from = nodeName;

    /*
     * Return the modified message to the application
     * for radio transmission.
     */
    result.action = MeshRouteAction::FORWARD;

    return result;
}

/*
 * Check whether a message is addressed to this node.
 */
bool MeshRouter::isAddressedToThisNode(
    const MeshMessage& message
) const {

    return message.to == nodeName;
}

/*
 * Check whether a message is a broadcast.
 *
 * Broadcast messages are intended for all nodes.
 */
bool MeshRouter::isBroadcastMessage(
    const MeshMessage& message
) const {

    return message.to == "all" ||
           message.to == "broadcast";
}

/*
 * Remove expired message-cache entries.
 *
 * Call this periodically from the application loop.
 */
void MeshRouter::cleanup() {

    messageCache.cleanup();
}

/*
 * Change repeater mode while the device is running.
 */
void MeshRouter::setRepeaterEnabled(bool enabled) {

    repeaterEnabled = enabled;
}

/*
 * Return whether repeater mode is enabled.
 */
bool MeshRouter::isRepeaterEnabled() const {

    return repeaterEnabled;
}

/*
 * Return this router's configured node name.
 */
const String& MeshRouter::getNodeName() const {

    return nodeName;
}

/*
 * Return the number of occupied message-cache entries.
 */
uint8_t MeshRouter::getCacheSize() const {

    return messageCache.size();
}

/*
 * Mark a message as successfully forwarded.
 *
 * This function must only be called after the radio driver
 * confirms successful transmission.
 *
 * Failed transmissions must not set the forwarded flag.
 */
void MeshRouter::markForwarded(const MeshMessage& message) {

    MessageCacheEntry* entry =
        messageCache.find(
            message.id,
            message.origin,
            message.type
        );

    if (entry != nullptr) {
        messageCache.markForwarded(entry);
    }
}

/*
 * Mark a locally addressed command as executed.
 *
 * The application should call this after the physical
 * operation has been carried out.
 */
void MeshRouter::markExecuted(const MeshMessage& message) {

    MessageCacheEntry* entry =
        messageCache.find(
            message.id,
            message.origin,
            message.type
        );

    if (entry != nullptr) {
        messageCache.markExecuted(entry);
    }
}

/*
 * Mark that an acknowledgement has been received.
 */
void MeshRouter::markAckSeen(const MeshMessage& message) {

    MessageCacheEntry* entry =
        messageCache.find(
            message.id,
            message.origin,
            message.type
        );

    if (entry != nullptr) {
        messageCache.markAckSeen(entry);
    }
}

/*
 * Provide access to the underlying message cache.
 *
 * This allows application code to inspect duplicate state
 * and determine whether a command has already been executed.
 */
MessageCache& MeshRouter::getMessageCache() {

    return messageCache;
}
