
/*
 * MessageCache.cpp
 *
 * Implementation of the mesh message cache.
 */

#include "MessageCache.h"

/*
 * Initialise the cache.
 *
 * All entries are cleared so that no previous message state
 * is assumed after a device restart.
 */
void MessageCache::begin() {
    clear();
}

/*
 * Find an existing message using its unique protocol identity.
 *
 * The combination of ID, origin and type prevents collisions
 * between different message categories or originating nodes.
 */
MessageCacheEntry* MessageCache::find(
    const String& id,
    const String& origin,
    MeshMessageType type
) {
    for (uint8_t i = 0; i < MESH_CACHE_CAPACITY; i++) {

        MessageCacheEntry& entry = entries[i];

        if (!entry.occupied) {
            continue;
        }

        if (entry.id == id &&
            entry.origin == origin &&
            entry.type == type) {

            return &entry;
        }
    }

    return nullptr;
}

/*
 * Find an unused cache entry.
 *
 * Returns nullptr when all entries are occupied.
 */
MessageCacheEntry* MessageCache::findFreeEntry() {
    for (uint8_t i = 0; i < MESH_CACHE_CAPACITY; i++) {

        if (!entries[i].occupied) {
            return &entries[i];
        }
    }

    return nullptr;
}

/*
 * Find the oldest entry that can safely be reused.
 *
 * Entries belonging to commands that have not yet executed
 * are protected against premature removal.
 *
 * This prevents a pending command from being forgotten while
 * it is still being processed.
 */
MessageCacheEntry* MessageCache::findOldestReusableEntry() {
    MessageCacheEntry* oldest = nullptr;

    for (uint8_t i = 0; i < MESH_CACHE_CAPACITY; i++) {

        MessageCacheEntry& entry = entries[i];

        if (!entry.occupied) {
            continue;
        }

        /*
         * An unexecuted command must not be discarded.
         */
        if (entry.type == MeshMessageType::COMMAND &&
            !entry.executed) {
            continue;
        }

        if (oldest == nullptr ||
            static_cast<int32_t>(
                entry.lastSeenAt - oldest->lastSeenAt
            ) < 0) {

            oldest = &entry;
        }
    }

    return oldest;
}

/*
 * Add a new message to the cache.
 *
 * The caller should check find() first if it needs to
 * distinguish new messages from duplicates.
 */
MessageCacheEntry* MessageCache::add(
    const String& id,
    const String& origin,
    MeshMessageType type
) {
    if (id.isEmpty() || origin.isEmpty() ||
        type == MeshMessageType::UNKNOWN) {
        return nullptr;
    }

    // Do not create a second entry for the same message.
    MessageCacheEntry* existing = find(id, origin, type);

    if (existing != nullptr) {
        markSeen(existing);
        return existing;
    }

    MessageCacheEntry* entry = findFreeEntry();

    if (entry == nullptr) {
        entry = findOldestReusableEntry();
    }

    if (entry == nullptr) {
        return nullptr;
    }

    *entry = MessageCacheEntry();

    entry->occupied = true;
    entry->id = id;
    entry->origin = origin;
    entry->type = type;
    entry->createdAt = millis();
    entry->lastSeenAt = entry->createdAt;

    return entry;
}

/*
 * Find a message or create it if it does not exist.
 *
 * This is a convenience function for receive handlers.
 */
MessageCacheEntry* MessageCache::findOrAdd(
    const String& id,
    const String& origin,
    MeshMessageType type
) {
    MessageCacheEntry* entry = find(id, origin, type);

    if (entry != nullptr) {
        markSeen(entry);
        return entry;
    }

    return add(id, origin, type);
}

/*
 * Refresh the last-seen time of an entry.
 *
 * The timestamp is updated whenever a duplicate is received.
 */
void MessageCache::markSeen(MessageCacheEntry* entry) {
    if (entry == nullptr || !entry->occupied) {
        return;
    }

    entry->lastSeenAt = millis();
}

/*
 * Record that a command has been executed.
 *
 * Once this flag is set, duplicate commands must not trigger
 * the same physical action again.
 */
void MessageCache::markExecuted(MessageCacheEntry* entry) {
    if (entry == nullptr || !entry->occupied) {
        return;
    }

    entry->executed = true;
    entry->lastSeenAt = millis();
}

/*
 * Record that an acknowledgement has been received.
 */
void MessageCache::markAckSeen(MessageCacheEntry* entry) {
    if (entry == nullptr || !entry->occupied) {
        return;
    }

    entry->ackSeen = true;
    entry->lastSeenAt = millis();
}

/*
 * Record that a message has been forwarded.
 */
void MessageCache::markForwarded(MessageCacheEntry* entry) {
    if (entry == nullptr || !entry->occupied) {
        return;
    }

    entry->forwarded = true;
    entry->lastSeenAt = millis();
}


/*
 * Save an encoded acknowledgement.
 *
 * The ACK is stored with the original command so that
 * duplicate commands can receive the same acknowledgement
 * without executing the relay action again.
 */
void MessageCache::saveAck(
    MessageCacheEntry* entry,
    const String& ackPacket
) {
    if (entry == nullptr || !entry->occupied) {
        return;
    }

    entry->savedAck = ackPacket;
    entry->lastSeenAt = millis();
}

/*
 * Retrieve a previously saved acknowledgement.
 *
 * Returns false if no ACK has been saved.
 */
bool MessageCache::getSavedAck(
    const MessageCacheEntry* entry,
    String& ackPacket
) const {
    if (entry == nullptr ||
        !entry->occupied ||
        entry->savedAck.isEmpty()) {
        return false;
    }

    ackPacket = entry->savedAck;

    return true;
}


/*
 * Remove expired cache entries.
 *
 * Commands that have not yet executed are protected.
 * This prevents a pending command from being forgotten
 * and accidentally executed again when it is received.
 *
 * Unsigned subtraction is safe across millis() rollover,
 * provided the expiry interval is below half the timer range.
 */
void MessageCache::cleanup() {

    const uint32_t now = millis();

    for (uint8_t i = 0; i < MESH_CACHE_CAPACITY; i++) {

        MessageCacheEntry& entry = entries[i];

        if (!entry.occupied) {
            continue;
        }

        /*
         * Keep commands that have not yet been executed.
         */
        if (entry.type == MeshMessageType::COMMAND &&
            !entry.executed) {
            continue;
        }

        /*
         * Expire other entries after the configured timeout.
         */
        if ((uint32_t)(now - entry.lastSeenAt) >=
            MESH_CACHE_EXPIRY_MS) {

            entry = MessageCacheEntry();
        }
    }
}

/*
 * Count the occupied cache entries.
 */
uint8_t MessageCache::size() const {
    uint8_t count = 0;

    for (uint8_t i = 0; i < MESH_CACHE_CAPACITY; i++) {

        if (entries[i].occupied) {
            count++;
        }
    }

    return count;
}

/*
 * Clear every cache entry.
 */
void MessageCache::clear() {
    for (uint8_t i = 0; i < MESH_CACHE_CAPACITY; i++) {
        entries[i] = MessageCacheEntry();
    }
}
