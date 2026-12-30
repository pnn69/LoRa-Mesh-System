
#pragma once

/*
 * MessageCache.h
 *
 * Tracks recently received mesh messages.
 *
 * Its main purpose is to prevent duplicate commands from
 * executing more than once.
 *
 * The cache is shared by all mesh device types.
 */

#include <Arduino.h>
#include "MeshProtocol.h"

// Maximum number of messages held in the cache.
static constexpr uint8_t MESH_CACHE_CAPACITY = 32;

// Time after which an unused cache entry can be removed.
// 15 minutes, expressed in milliseconds.
static constexpr uint32_t MESH_CACHE_EXPIRY_MS = 15UL * 60UL * 1000UL;

/*
 * MessageCacheEntry
 *
 * Stores information about one recently received message.
 */
struct MessageCacheEntry {
    bool occupied = false;

    String id;
    String origin;
    MeshMessageType type = MeshMessageType::UNKNOWN;

    bool executed = false;
    bool ackSeen = false;
    bool forwarded = false;

    uint32_t createdAt = 0;
    uint32_t lastSeenAt = 0;
};

/*
 * MessageCache
 *
 * Provides fixed-capacity duplicate detection and expiry.
 *
 * A fixed-size array is used to avoid unpredictable memory
 * allocation while the mesh network is running.
 */
class MessageCache {
public:

    /*
     * Initialise all cache entries as unused.
     */
    void begin();

    /*
     * Look up a message by its ID, origin and type.
     *
     * Returns a pointer to the matching entry.
     * Returns nullptr when the message is not cached.
     */
    MessageCacheEntry* find(
        const String& id,
        const String& origin,
        MeshMessageType type
    );

    /*
     * Insert a new message into the cache.
     *
     * If the cache is full, the oldest eligible entry is reused.
     *
     * Returns a pointer to the new entry.
     * Returns nullptr if no entry can safely be reused.
     */
    MessageCacheEntry* add(
        const String& id,
        const String& origin,
        MeshMessageType type
    );

    /*
     * Find a message or create a cache entry for it.
     */
    MessageCacheEntry* findOrAdd(
        const String& id,
        const String& origin,
        MeshMessageType type
    );

    /*
     * Update the last-seen timestamp for a cached message.
     */
    void markSeen(MessageCacheEntry* entry);

    /*
     * Mark that a command has been executed.
     *
     * This flag is important for relay duplicate protection.
     */
    void markExecuted(MessageCacheEntry* entry);

    /*
     * Mark that an acknowledgement has been received.
     */
    void markAckSeen(MessageCacheEntry* entry);

    /*
     * Mark that a message has been forwarded.
     */
    void markForwarded(MessageCacheEntry* entry);

    /*
     * Remove expired cache entries.
     *
     * Call periodically from the main application loop.
     */
    void cleanup();

    /*
     * Return the number of currently occupied entries.
     */
    uint8_t size() const;

    /*
     * Remove all entries.
     *
     * Intended for initialisation and diagnostics.
     */
    void clear();

private:

    MessageCacheEntry entries[MESH_CACHE_CAPACITY];

    /*
     * Return the first unused entry.
     */
    MessageCacheEntry* findFreeEntry();

    /*
     * Return the oldest entry that is safe to reuse.
     */
    MessageCacheEntry* findOldestReusableEntry();
};
