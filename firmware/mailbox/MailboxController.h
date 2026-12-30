#pragma once

#include <Arduino.h>
#include <functional>

#include "../common/MeshProtocol.h"

class MailboxController
{
public:
    using PacketSender = std::function<bool(const String& packet)>;

    void begin(const char* mailboxName);
    void setPacketSender(PacketSender sender);
    void setBatteryMillivolts(uint32_t batteryMv);

    bool sendEvent(const char* eventName, int32_t count = 1);
    bool sendHeartbeat();
    bool handleAcknowledgement(const MeshMessage& message);
    void loop();

private:
    String name;
    uint32_t batteryMv = 0;
    uint32_t nextHeartbeatMs = 0;
    PacketSender packetSender;
    uint32_t messageSequence = 1;

    bool sendMessage(MeshMessage& message);
};
