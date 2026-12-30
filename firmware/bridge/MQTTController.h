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
        std::function<void(const char* topic, uint8_t* payload, unsigned int length)>;

    MQTTController();

    void setMessageCallback(MessageCallback callback);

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
    bool publish(const char* topic, const uint8_t* payload, unsigned int length);
    bool subscribe(const char* topic);

private:
    WiFiClient wifiClient;
    PubSubClient mqttClient;
    MessageCallback messageCallback;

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
};
