
#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <functional>
#include <PubSubClient.h>

class MQTTController
{
public:
    using MessageCallback =
        std::function<void(const char*, uint8_t*, unsigned int)>;

    // Reports actual MQTT receive and publish activity.
    using TrafficCallback =
        std::function<void(
            const char* direction,
            const char* topic,
            const uint8_t* payload,
            unsigned int length,
            bool success
        )>;

    MQTTController();

    void setMessageCallback(MessageCallback callback);
    void setTrafficCallback(TrafficCallback callback);

    bool begin(
        const char* broker,
        uint16_t port,
        const char* clientId,
        const char* username,
        const char* password
    );

    void loop();

    bool connected();
    bool connect();

    bool publish(const char* topic, const char* payload);

    bool publish(
        const char* topic,
        const uint8_t* payload,
        unsigned int length
    );

    bool subscribe(const char* topic);

private:
    WiFiClient wifiClient;
    PubSubClient mqttClient;

    MessageCallback messageCallback;
    TrafficCallback trafficCallback;

    const char* brokerAddress = nullptr;
    uint16_t brokerPort = 1883;
    const char* mqttClientId = nullptr;
    const char* mqttUsername = nullptr;
    const char* mqttPassword = nullptr;

    void handleMessage(
        const char* topic,
        uint8_t* payload,
        unsigned int length
    );

    void recordTraffic(
        const char* direction,
        const char* topic,
        const uint8_t* payload,
        unsigned int length,
        bool success
    );
};
