
#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <time.h>

class WebMonitor
{
public:
    void begin();
    void update();

    void setSystemStatus(
        bool wifiConnected,
        const String& ipAddress,
        bool mqttConnected,
        bool radioReady,
        uint8_t queuedCommands,
        uint32_t uptimeSeconds,
        uint32_t freeHeap
    );

    void addRadioEvent(
        const String& direction,
        const String& payload,
        int16_t rssi,
        float snr,
        bool transmissionSuccessful
    );

    // Records an actual MQTT receive or publish event.
    void addMqttEvent(
        const char* direction,
        const char* topic,
        const uint8_t* payload,
        unsigned int length,
        bool success
    );

private:
    static constexpr uint8_t EVENT_HISTORY_SIZE = 20;
    static constexpr uint8_t MQTT_HISTORY_SIZE = 20;
    static constexpr uint16_t MQTT_PAYLOAD_LIMIT = 160;

    struct RadioEvent
    {
        time_t timestamp = 0;
        bool timestampValid = false;

        String direction;
        String from;
        String to;
        String command;
        String messageId;
        String route;

        int16_t rssi = 0;
        float snr = 0.0f;

        String status;
        String payload;
    };

    struct MqttEvent
    {
        time_t timestamp = 0;
        bool timestampValid = false;

        String direction;
        String topic;
        String payload;
        String status;
    };

    WebServer server{80};

    bool wifiConnected = false;
    bool mqttConnected = false;
    bool radioReady = false;

    String ipAddress = "0.0.0.0";

    uint8_t queuedCommands = 0;
    uint32_t uptimeSeconds = 0;
    uint32_t freeHeap = 0;

    RadioEvent events[EVENT_HISTORY_SIZE];
    uint8_t nextEventIndex = 0;
    uint8_t eventCount = 0;

    MqttEvent mqttEvents[MQTT_HISTORY_SIZE];
    uint8_t nextMqttEventIndex = 0;
    uint8_t mqttEventCount = 0;

    void registerRoutes();
    void handleRoot();
    void handleMqttPage();
    void handleApiStatus();
    void handleApiMqtt();

    void storeEvent(const RadioEvent& event);
    void extractPacketInformation(
        RadioEvent& event,
        const String& payload
    );

    void eventToJson(
        JsonObject output,
        const RadioEvent& event
    ) const;

    void mqttEventToJson(
        JsonObject output,
        const MqttEvent& event
    ) const;
};
