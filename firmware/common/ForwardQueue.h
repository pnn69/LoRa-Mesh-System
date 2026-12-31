
#pragma once

/*
 * ForwardQueue.h
 *
 * Manages delayed mesh message forwarding.
 *
 * Responsibilities:
 * - Store messages waiting to be forwarded.
 * - Prevent duplicate queue entries.
 * - Schedule an initial random transmission delay.
 * - Retry failed transmissions.
 * - Remove messages after successful transmission.
 *
 * Radio hardware is not accessed by this class.
 */

#include <Arduino.h>
#include "MeshProtocol.h"


// Maximum number of messages waiting for forwarding.
static constexpr uint8_t FORWARD_QUEUE_CAPACITY = 8;


// Retry delay after a failed radio transmission.
static constexpr uint32_t FORWARD_RETRY_INTERVAL_MS =
    3000UL;


// Initial forwarding delay limits.
static constexpr uint16_t FORWARD_MIN_DELAY_MS = 150;
static constexpr uint16_t FORWARD_MAX_DELAY_MS = 350;


/*
 * One pending forwarding entry.
 */
struct ForwardQueueEntry {

    bool occupied = false;

    bool transmissionInProgress = false;

    MeshMessage message;

    String encodedPacket;

    uint32_t scheduledAt = 0;

    uint32_t nextAttemptAt = 0;

    uint32_t attemptCount = 0;
};


/*
 * ForwardQueue
 *
 * Stores and schedules messages awaiting transmission.
 */
class ForwardQueue {

public:

    /*
     * Initialise the forwarding queue.
     */
    void begin();


    /*
     * Add a message to the forwarding queue.
     *
     * message:
     *     Mesh message to forward.
     *
     * encodedPacket:
     *     JSON packet ready for radio transmission.
     *
     * initialDelayMs:
     *     Delay before the first transmission.
     *
     * now:
     *     Current millis() value.
     *
     * Returns false if the queue is full or the message
     * is already waiting in the queue.
     */
    bool enqueue(
        const MeshMessage& message,
        const String& encodedPacket,
        uint16_t initialDelayMs,
        uint32_t now
    );


    /*
     * Retrieve the next message whose transmission time
     * has arrived.
     *
     * Returns false when no message is ready.
     *
     * The selected entry is marked as in progress until
     * completeAttempt() is called.
     */
    bool getNextDue(
        MeshMessage& message,
        String& encodedPacket,
        uint32_t now
    );


    /*
     * Report the result of a radio transmission.
     *
     * success:
     *     true when the radio confirms transmission.
     *
     * On success, the queue entry is removed.
     *
     * On failure, it remains queued and is scheduled
     * for another attempt after three seconds.
     */
    bool completeAttempt(
        const MeshMessage& message,
        bool success,
        uint32_t now
    );


    /*
     * Remove all pending messages.
     */
    void clear();


    /*
     * Return the number of occupied queue entries.
     */
    uint8_t size() const;


    /*
     * Return true when the queue contains no messages.
     */
    bool isEmpty() const;


private:

    ForwardQueueEntry entries[FORWARD_QUEUE_CAPACITY];


    /*
     * Find an existing entry using message identity.
     */
    ForwardQueueEntry* find(
        const MeshMessage& message
    );


    /*
     * Find an unused queue slot.
     */
    ForwardQueueEntry* findFreeEntry();


    /*
     * Compare two message identities.
     */
    bool sameMessage(
        const MeshMessage& first,
        const MeshMessage& second
    ) const;
};
