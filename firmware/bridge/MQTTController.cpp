
#include "MQTTController.h"

MQTTController::MQTTController()
    : mqttClient(wifiClient)
{
}

void MQTTController::setMessageCallback(MessageCallback callback)
{
    messageCallback = callback;
}

void MQTTController::setTrafficCallback(TrafficCallback callback)
{
    trafficCallback = callback;
}

bool MQTTController::begin(
    const char* broker,
    uint16_t port,
    const char* clientId,
    const char* username,
    const char* password
)
{
    brokerAddress = broker;
    brokerPort = port;
    mqttClientId = clientId;
    mqttUsername = username;
    mqttPassword = password;

    mqttClient.setServer(brokerAddress, brokerPort);

    mqttClient.setCallback(
        [this](const char* topic, uint8_t* payload, unsigned int length)
        {
            handleMessage(topic, payload, length);
        }
    );

    return true;
}

void MQTTController::loop()
{
    mqttClient.loop();
}

bool MQTTController::connected()
{
    return mqttClient.connected();
}

bool MQTTController::connect()
{
    if (mqttClient.connected())
    {
        return true;
    }

    if (!brokerAddress || !mqttClientId)
    {
        return false;
    }

    if (mqttUsername && mqttPassword &&
        mqttUsername[0] != '\0')
    {
        return mqttClient.connect(
            mqttClientId,
            mqttUsername,
            mqttPassword
        );
    }

    return mqttClient.connect(mqttClientId);
}

bool MQTTController::publish(
    const char* topic,
    const char* payload
)
{
    if (!topic || !payload)
    {
        return false;
    }

    if (!mqttClient.connected())
    {
        recordTraffic(
            "TX", topic,
            reinterpret_cast<const uint8_t*>(payload),
            strlen(payload), false
        );

        return false;
    }

    bool success = mqttClient.publish(topic, payload);

    recordTraffic(
        "TX", topic,
        reinterpret_cast<const uint8_t*>(payload),
        strlen(payload), success
    );

    return success;
}

bool MQTTController::publish(
    const char* topic,
    const uint8_t* payload,
    unsigned int length
)
{
    if (!topic || (!payload && length > 0))
    {
        return false;
    }

    if (!mqttClient.connected())
    {
        recordTraffic("TX", topic, payload, length, false);
        return false;
    }

    bool success = mqttClient.publish(topic, payload, length);

    recordTraffic("TX", topic, payload, length, success);

    return success;
}

bool MQTTController::subscribe(const char* topic)
{
    if (!mqttClient.connected() || !topic)
    {
        return false;
    }

    return mqttClient.subscribe(topic);
}

void MQTTController::handleMessage(
    const char* topic,
    uint8_t* payload,
    unsigned int length
)
{
    // Record the message actually received from the MQTT broker.
    recordTraffic("RX", topic, payload, length, true);

    // Preserve the existing Home Assistant message callback.
    if (messageCallback)
    {
        messageCallback(topic, payload, length);
    }
}

void MQTTController::recordTraffic(
    const char* direction,
    const char* topic,
    const uint8_t* payload,
    unsigned int length,
    bool success
)
{
    if (trafficCallback)
    {
        trafficCallback(
            direction,
            topic,
            payload,
            length,
            success
        );
    }
}
