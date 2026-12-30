#include "MailboxController.h"
#include "Config.h"

void MailboxController::begin(const char* mailboxName)
{
    name = mailboxName ? mailboxName : "";
    nextHeartbeatMs =
        millis() + MAILBOX_HEARTBEAT_INTERVAL_MS;
}

void MailboxController::setPacketSender(PacketSender sender)
{
    packetSender = sender;
}

void MailboxController::setBatteryMillivolts(uint32_t millivolts)
{
    batteryMv = millivolts;
}

bool MailboxController::sendEvent(
    const char* eventName,
    int32_t count
)
{
    if (!eventName)
    {
        return false;
    }

    MeshMessage message;
    message.type = MeshMessageType::EVENT;
    message.id = String(messageSequence++);
    message.from = name;
    message.origin = name;
    message.to = "broadcast";
    message.count = count;
    message.batteryMv = batteryMv;
    message.data["event"] = eventName;

    return sendMessage(message);
}

bool MailboxController::sendHeartbeat()
{
    MeshMessage message;
    message.type = MeshMessageType::HEARTBEAT;
    message.id = String(messageSequence++);
    message.from = name;
    message.origin = name;
    message.to = "broadcast";
    message.batteryMv = batteryMv;

    return sendMessage(message);
}

bool MailboxController::handleAcknowledgement(
    const MeshMessage& message
)
{
    return message.type == MeshMessageType::ACK &&
           message.to == name;
}

void MailboxController::loop()
{
    if (nextHeartbeatMs == 0)
    {
        return;
    }

    const uint32_t now = millis();

    if (static_cast<int32_t>(now - nextHeartbeatMs) >= 0)
    {
        sendHeartbeat();
        nextHeartbeatMs = now + MAILBOX_HEARTBEAT_INTERVAL_MS;
    }
}

bool MailboxController::sendMessage(MeshMessage& message)
{
    if (!packetSender)
    {
        return false;
    }

    String packet;

    if (!meshEncodeMessage(message, packet))
    {
        return false;
    }

    return packetSender(packet);
}
