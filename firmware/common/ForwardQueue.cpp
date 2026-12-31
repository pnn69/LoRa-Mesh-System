
/*
 * ForwardQueue.cpp
 *
 * Implementation of the mesh forwarding queue.
 */

#include "ForwardQueue.h"


/*
 * Initialise all queue entries.
 */
void ForwardQueue::begin()
{
    clear();
}


/*
 * Compare the identity of two messages.
 *
 * The combination of ID, origin and message type
 * identifies one mesh message.
 */
bool ForwardQueue::sameMessage(
    const MeshMessage& first,
    const MeshMessage& second
) const
{
    return first.id == second.id &&
           first.origin == second.origin &&
           first.type == second.type;
}


/*
 * Find an existing queue entry for a message.
 */
ForwardQueueEntry* ForwardQueue::find(
    const MeshMessage& message
)
{
    for (uint8_t i = 0; i < FORWARD_QUEUE_CAPACITY; i++)
    {
        if (
            entries[i].occupied &&
            sameMessage(entries[i].message, message)
        )
        {
            return &entries[i];
        }
    }

    return nullptr;
}


/*
 * Find an unused queue entry.
 */
ForwardQueueEntry* ForwardQueue::findFreeEntry()
{
    for (uint8_t i = 0; i < FORWARD_QUEUE_CAPACITY; i++)
    {
        if (!entries[i].occupied)
        {
            return &entries[i];
        }
    }

    return nullptr;
}


/*
 * Add a message to the forwarding queue.
 *
 * A message already present in the queue is not added
 * again. The original scheduled transmission is preserved.
 */
bool ForwardQueue::enqueue(
    const MeshMessage& message,
    const String& encodedPacket,
    uint16_t initialDelayMs,
    uint32_t now
)
{
    if (
        message.id.isEmpty() ||
        message.origin.isEmpty() ||
        encodedPacket.isEmpty()
    )
    {
        return false;
    }

    /*
     * Do not queue the same message twice.
     */
    if (find(message) != nullptr)
    {
        return false;
    }

    ForwardQueueEntry* entry = findFreeEntry();

    if (entry == nullptr)
    {
        return false;
    }

    /*
     * Initialise the new queue entry.
     */
    entry->occupied = true;
    entry->transmissionInProgress = false;

    entry->message = message;
    entry->encodedPacket = encodedPacket;

    entry->scheduledAt = now + initialDelayMs;
    entry->nextAttemptAt = entry->scheduledAt;

    entry->attemptCount = 0;

    return true;
}


/*
 * Return the next message whose scheduled transmission
 * time has arrived.
 *
 * Signed subtraction makes the time comparison safe
 * across millis() rollover, provided delays remain
 * shorter than half the uint32_t range.
 */
bool ForwardQueue::getNextDue(
    MeshMessage& message,
    String& encodedPacket,
    uint32_t now
)
{
    for (uint8_t i = 0; i < FORWARD_QUEUE_CAPACITY; i++)
    {
        ForwardQueueEntry& entry = entries[i];

        if (!entry.occupied)
        {
            continue;
        }

        if (entry.transmissionInProgress)
        {
            continue;
        }

        if (
            static_cast<int32_t>(
                now - entry.nextAttemptAt
            ) < 0
        )
        {
            continue;
        }

        /*
         * Reserve this entry until the radio result
         * is reported through completeAttempt().
         */
        entry.transmissionInProgress = true;
        entry.attemptCount++;

        message = entry.message;
        encodedPacket = entry.encodedPacket;

        return true;
    }

    return false;
}


/*
 * Complete a transmission attempt.
 *
 * Successful transmission:
 *     Remove the queue entry.
 *
 * Failed transmission:
 *     Schedule another attempt after three seconds.
 */
bool ForwardQueue::completeAttempt(
    const MeshMessage& message,
    bool success,
    uint32_t now
)
{
    ForwardQueueEntry* entry = find(message);

    if (entry == nullptr)
    {
        return false;
    }

    if (!entry->transmissionInProgress)
    {
        return false;
    }

    if (success)
    {
        /*
         * Transmission succeeded.
         * Release the queue entry.
         */
        *entry = ForwardQueueEntry();

        return true;
    }

    /*
     * Transmission failed.
     * Keep the message for another attempt.
     */
    entry->transmissionInProgress = false;

    entry->nextAttemptAt =
        now + FORWARD_RETRY_INTERVAL_MS;

    return true;
}


/*
 * Clear all pending forwarding entries.
 */
void ForwardQueue::clear()
{
    for (uint8_t i = 0; i < FORWARD_QUEUE_CAPACITY; i++)
    {
        entries[i] = ForwardQueueEntry();
    }
}


/*
 * Return the number of occupied entries.
 */
uint8_t ForwardQueue::size() const
{
    uint8_t count = 0;

    for (uint8_t i = 0; i < FORWARD_QUEUE_CAPACITY; i++)
    {
        if (entries[i].occupied)
        {
            count++;
        }
    }

    return count;
}


/*
 * Return whether the queue is empty.
 */
bool ForwardQueue::isEmpty() const
{
    return size() == 0;
}
