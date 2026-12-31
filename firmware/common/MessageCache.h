
#pragma once

#include <Arduino.h>
#include "MeshProtocol.h"

static constexpr uint8_t MESH_CACHE_CAPACITY = 32;

static constexpr uint32_t MESH_CACHE_EXPIRY_MS =
    15UL * 60UL * 1000UL;

/*
 * State belonging to one cached mesh message.
 */
struct MessageCacheEntry {

    bool occupied = false;

    String id;
    String origin;

    MeshMessageType type = MeshMessageType::UNKNOWN;

    bool executed = false;
    bool ackSeen = false;
    bool forwarded = false;

    /*
     * Encoded ACK saved after local command execution.
     */
    String savedAck;

    uint32_t createdAt = 0;
    uint32_t lastSeenAt = 0;
};

class MessageCache {

public:

    void begin();

    MessageCacheEntry* find(
        const String& id,
        const String& origin,
        MeshMessageType type
    );

    MessageCacheEntry* add(
        const String& id,
        const String& origin,
        MeshMessageType type
    );

    MessageCacheEntry* findOrAdd(
        const String& id,
        const String& origin,
        MeshMessageType type
    );

    void markSeen(MessageCacheEntry* entry);

    void markExecuted(MessageCacheEntry* entry);

    void markAckSeen(MessageCacheEntry* entry);

    void markForwarded(MessageCacheEntry* entry);

    /*
     * Save an encoded acknowledgement.
     */
    void saveAck(
        MessageCacheEntry* entry,
        const String& ackPacket
    );

    /*
     * Retrieve a previously saved acknowledgement.
     */
    bool getSavedAck(
        const MessageCacheEntry* entry,
        String& ackPacket
    ) const;

    void cleanup();

    uint8_t size() const;

    void clear();

private:

    MessageCacheEntry entries[MESH_CACHE_CAPACITY];

    MessageCacheEntry* findFreeEntry();

    MessageCacheEntry* findOldestReusableEntry();
};
