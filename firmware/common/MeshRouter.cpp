
/*
 * MeshRouter.cpp
 *
 * Implementation of mesh message routing.
 *
 * MessageCache implementation belongs exclusively in
 * MessageCache.cpp.
 */

#include "MeshRouter.h"


/*
 * Initialise the router for this node.
 */
void MeshRouter::begin(
    const String& localNodeName,
    bool enableRepeater
) {
    nodeName = localNodeName;
    repeaterEnabled = enableRepeater;

    messageCache.begin();

    initialised = !nodeName.isEmpty();
}


/*
 * Process an incoming mesh message and determine what
 * this node should do with it.
 *
 * Duplicate detection is based on whether the cache entry
 * existed BEFORE this packet was processed.
 *
 * This avoids relying on millis() timestamp comparisons,
 * which can fail when two packets arrive during the same
 * millisecond.
 */
MeshRouteResult MeshRouter::process(
    const MeshMessage& incoming
) {
    MeshRouteResult result;
    result.message = incoming;

    if (!initialised || !meshValidateMessage(incoming)) {
        result.action = MeshRouteAction::REJECT;
        return result;
    }

    /*
     * Look for an existing cache entry before adding one.
     */
    MessageCacheEntry* cacheEntry =
        messageCache.find(
            incoming.id,
            incoming.origin,
            incoming.type
        );

    /*
     * An existing entry means this message has been seen
     * before by this node.
     */
    const bool duplicate = (cacheEntry != nullptr);

    /*
     * Create a cache entry for a new message.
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
     * Update the last-seen timestamp.
     */
    messageCache.markSeen(cacheEntry);

    /*
     * ACK messages use reverse-route processing.
     */
    if (incoming.type == MeshMessageType::ACK) {
        return processAck(
            incoming,
            cacheEntry,
            duplicate
        );
    }

    /*
     * All other message types use normal routing.
     */
    return processForwardableMessage(
        incoming,
        cacheEntry,
        duplicate
    );
}


/*
 * Process an ACK travelling backwards along its
 * original command route.
 */
MeshRouteResult MeshRouter::processAck(
    const MeshMessage& incoming,
    MessageCacheEntry* cacheEntry,
    bool duplicate
) {
    MeshRouteResult result;
    result.message = incoming;
    result.duplicate = duplicate;

    if (
        incoming.pathLength < 2 ||
        incoming.ackPos >= incoming.pathLength - 1
    ) {
        result.action = MeshRouteAction::REJECT;
        return result;
    }

    if (incoming.path[incoming.ackPos] != nodeName) {
        result.action = MeshRouteAction::IGNORE;
        return result;
    }

    if (
        incoming.from !=
        incoming.path[incoming.ackPos + 1]
    ) {
        result.action = MeshRouteAction::REJECT;
        return result;
    }

    if (duplicate && cacheEntry->forwarded) {
        result.action = MeshRouteAction::IGNORE;
        return result;
    }

    /*
     * ACK has reached its original destination.
     */
    if (incoming.ackPos == 0) {
        result.action = MeshRouteAction::DELIVER_LOCAL;
        return result;
    }

    /*
     * Move one position backwards along the route.
     */
    result.message.ackPos--;

    result.message.to =
        result.message.path[result.message.ackPos];

    result.message.from = nodeName;

    result.action = MeshRouteAction::FORWARD;

    return result;
}


/*
 * Process commands, heartbeats and other forwardable
 * messages.
 */
MeshRouteResult MeshRouter::processForwardableMessage(
    const MeshMessage& incoming,
    MessageCacheEntry* cacheEntry,
    bool duplicate
) {
    MeshRouteResult result;
    result.message = incoming;
    result.duplicate = duplicate;

    const bool addressedHere =
        isAddressedToThisNode(incoming);

    const bool broadcast =
        isBroadcastMessage(incoming);

    /*
     * A message already containing this node in its route
     * must not be forwarded back through this node.
     */
    if (meshPathContainsNode(incoming, nodeName)) {
        result.action = MeshRouteAction::REJECT;
        return result;
    }

    /*
     * Deliver a locally addressed message.
     */
    if (addressedHere || broadcast) {

        if (!meshAddPathNode(result.message, nodeName)) {
            result.action = MeshRouteAction::REJECT;
            return result;
        }

        if (!broadcast || !repeaterEnabled) {
            result.action = MeshRouteAction::DELIVER_LOCAL;
            return result;
        }

        /*
         * Broadcasts are both delivered and forwarded
         * when repeating is enabled.
         */
        if (duplicate && cacheEntry->forwarded) {
            result.action = MeshRouteAction::DELIVER_LOCAL;
            return result;
        }

        if (incoming.hops >= MESH_MAX_HOPS) {
            result.action = MeshRouteAction::DELIVER_LOCAL;
            return result;
        }

        result.message.hops++;
        result.message.from = nodeName;

        result.action = MeshRouteAction::DELIVER_AND_FORWARD;
        return result;
    }

    /*
     * Messages for another node are ignored when this
     * node is not configured as a repeater.
     */
    if (!repeaterEnabled) {
        result.action = MeshRouteAction::IGNORE;
        return result;
    }

    /*
     * Enforce hop and route length limits.
     */
    if (
        incoming.hops >= MESH_MAX_HOPS ||
        incoming.pathLength >= MESH_MAX_PATH_LENGTH
    ) {
        result.action = MeshRouteAction::REJECT;
        return result;
    }

    /*
     * Do not forward the same message repeatedly after
     * a successful transmission.
     */
    if (duplicate && cacheEntry->forwarded) {
        result.action = MeshRouteAction::IGNORE;
        return result;
    }

    if (!meshAddPathNode(result.message, nodeName)) {
        result.action = MeshRouteAction::REJECT;
        return result;
    }

    result.message.hops++;
    result.message.from = nodeName;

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
 */
bool MeshRouter::isBroadcastMessage(
    const MeshMessage& message
) const {
    return message.to == "all" ||
           message.to == "broadcast";
}


/*
 * Clean expired cache entries.
 */
void MeshRouter::cleanup() {
    messageCache.cleanup();
}


/*
 * Change repeater configuration at runtime.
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
 * Return this router's node name.
 */
const String& MeshRouter::getNodeName() const {
    return nodeName;
}


/*
 * Return the number of occupied cache entries.
 */
uint8_t MeshRouter::getCacheSize() const {
    return messageCache.size();
}


/*
 * Mark a message as successfully transmitted.
 *
 * Call this only after the radio confirms transmission.
 */
void MeshRouter::markForwarded(
    const MeshMessage& message
) {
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
 */
void MeshRouter::markExecuted(
    const MeshMessage& message
) {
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
 * Mark a command as acknowledged by its destination.
 */
void MeshRouter::markAckSeen(
    const MeshMessage& message
) {
    MessageCacheEntry* entry =
        messageCache.find(
            message.id,
            message.origin,
            MeshMessageType::COMMAND
        );

    if (entry != nullptr) {
        messageCache.markAckSeen(entry);
    }
}


/*
 * Give the application access to the cache.
 *
 * This is used to save and retrieve ACK packets.
 */
MessageCache& MeshRouter::getMessageCache() {
    return messageCache;
}
