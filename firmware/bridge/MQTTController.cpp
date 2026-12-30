#include "MQTTController.h"

MQTTController::MQTTController()
    : mqttClient(wifiClient)
{
}

void MQTTController::setMessageCallback(MessageCallback callback)
{
    messageCallback = callback;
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

/*
 * Check whether the MQTT broker connection is active.
 *
 * PubSubClient::connected() is not a const method,
 * so this function must not be declared const.
 */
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

bool MQTTController::publish(const char* topic, const char* payload)
{
    if (!mqttClient.connected())
    {
        return false;
    }

    return mqttClient.publish(topic, payload);
}

bool MQTTController::publish(
    const char* topic,
    const uint8_t* payload,
    unsigned int length
)
{
    if (!mqttClient.connected())
    {
        return false;
    }

    return mqttClient.publish(topic, payload, length);
}

bool MQTTController::subscribe(const char* topic)
{
    if (!mqttClient.connected())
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
    if (messageCallback)
    {
        messageCallback(topic, payload, length);
    }
}
