
/*
 * main.cpp
 *
 * T-Beam LoRa mesh bridge.
 *
 * Main responsibilities:
 * - SX1276 radio initialisation and reception.
 * - WiFiManager Wi-Fi configuration.
 * - MQTT connection and subscription.
 * - Home Assistant MQTT command queue.
 * - OTA firmware updates.
 * - MQTT publication of the bridge IP address.
 * - Communication with the separate WebMonitor module.
 *
 * The web page and event history are implemented in:
 * WebMonitor.h and WebMonitor.cpp.
 *
 * All normal commands originate from Home Assistant via MQTT.
 * No serial command interface is provided.
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <ArduinoOTA.h>
#include <cstring>

#include "Config.h"
#include "RadioDriver.h"
#include "MQTTController.h"
#include "WebMonitor.h"
#include "TimeManager.h"
#include "secrets.h"
#include "../common/MeshProtocol.h"


// ============================================================
// GLOBAL OBJECTS
// ============================================================

// LoRa radio driver.
RadioDriver radio;

// MQTT controller.
MQTTController mqtt;

// Wi-Fi configuration manager.
static WiFiManager wifiManager;

// Separate web monitoring module.
static WebMonitor webMonitor;

static TimeManager timeManager;

// ============================================================
// SYSTEM STATE
// ============================================================

static bool otaStarted = false;
static bool mqttConfigured = false;

// Last IP address successfully published to MQTT.
static String lastPublishedIp = "";


// ============================================================
// COMMAND QUEUE
// ============================================================

// Maximum number of MQTT commands waiting for LoRa transmission.
static constexpr uint8_t COMMAND_QUEUE_SIZE = 5;

static String commandQueue[COMMAND_QUEUE_SIZE];

static uint8_t queueReadIndex = 0;
static uint8_t queueWriteIndex = 0;
static uint8_t queuedCommands = 0;


// ============================================================
// CONNECTION RETRY TIMERS
// ============================================================

static uint32_t lastMqttAttempt = 0;
static uint32_t lastWifiAttempt = 0;

static constexpr uint32_t MQTT_RETRY_INTERVAL_MS = 5000UL;
static constexpr uint32_t WIFI_RETRY_INTERVAL_MS = 10000UL;


// ============================================================
// RADIO CONFIGURATION
// ============================================================

/*
 * Copy the central configuration into the radio driver's
 * hardware-independent configuration structure.
 */
static RadioConfig createRadioConfig()
{
    RadioConfig config;

    config.frequencyMHz = BRIDGE_RADIO_FREQUENCY_MHZ;
    config.bandwidthKHz = BRIDGE_RADIO_BANDWIDTH_KHZ;

    config.spreadingFactor = BRIDGE_RADIO_SPREADING_FACTOR;
    config.codingRate = BRIDGE_RADIO_CODING_RATE;

    config.syncWord = BRIDGE_RADIO_SYNC_WORD;
    config.outputPowerDbm = BRIDGE_RADIO_TX_POWER_DBM;

    config.preambleLength = BRIDGE_RADIO_PREAMBLE_LENGTH;

    return config;
}


// ============================================================
// RADIO INITIALISATION
// ============================================================

/*
 * Initialise the SX1276 radio and report its configuration.
 */
static bool initialiseRadio()
{
    Serial.println();
    Serial.println("========================================");
    Serial.println("          T-BEAM MESH BRIDGE");
    Serial.println("========================================");

    Serial.print("[SYSTEM] Bridge name: ");
    Serial.println(BRIDGE_NAME);

    Serial.println("[RADIO] Initialising SX1276...");

    RadioConfig config = createRadioConfig();

    if (!radio.begin(config))
    {
        Serial.print("[RADIO] Initialisation failed. Error: ");
        Serial.println(radio.getLastError());

        return false;
    }

    Serial.println("[RADIO] Initialisation successful");

    Serial.print("[RADIO] Frequency: ");
    Serial.print(config.frequencyMHz, 2);
    Serial.println(" MHz");

    Serial.print("[RADIO] Bandwidth: ");
    Serial.print(config.bandwidthKHz, 0);
    Serial.println(" kHz");

    Serial.print("[RADIO] Spreading factor: ");
    Serial.println(config.spreadingFactor);

    Serial.print("[RADIO] Coding rate: 4/");
    Serial.println(config.codingRate);

    Serial.print("[RADIO] Transmit power: ");
    Serial.print(config.outputPowerDbm);
    Serial.println(" dBm");

    return true;
}


// ============================================================
// WEB MONITOR STATUS UPDATE
// ============================================================

/*
 * Pass the latest bridge status to the separate web monitor.
 *
 * This function does not operate the web server itself.
 * It only provides the information that the monitor displays.
 *
 * It is called regularly from loop().
 */
static void updateWebMonitorStatus()
{
    bool wifiConnected = (WiFi.status() == WL_CONNECTED);

    String ipAddress = WiFi.localIP().toString();

    bool mqttConnected = mqtt.connected();

    bool radioReady = radio.isReady();

    uint32_t uptimeSeconds = millis() / 1000UL;

    uint32_t freeHeap = ESP.getFreeHeap();

    webMonitor.setSystemStatus(
        wifiConnected,
        ipAddress,
        mqttConnected,
        radioReady,
        queuedCommands,
        uptimeSeconds,
        freeHeap
    );
}


// ============================================================
// COMMAND QUEUE
// ============================================================

/*
 * Add an MQTT command to the local transmission queue.
 */
static bool enqueueCommand(const String& command)
{
    if (command.length() == 0 ||
        command.length() > BRIDGE_MAX_PACKET_SIZE)
    {
        Serial.println("[QUEUE] Rejected invalid packet length");
        return false;
    }

    if (queuedCommands >= COMMAND_QUEUE_SIZE)
    {
        Serial.println("[QUEUE] Full! Command rejected");
        return false;
    }

    commandQueue[queueWriteIndex] = command;

    queueWriteIndex =
        (queueWriteIndex + 1) % COMMAND_QUEUE_SIZE;

    queuedCommands++;

    Serial.print("[QUEUE] Command added. Waiting: ");
    Serial.println(queuedCommands);

    return true;
}


/*
 * Remove the oldest command from the queue.
 */
static bool dequeueCommand(String& command)
{
    if (queuedCommands == 0)
    {
        return false;
    }

    command = commandQueue[queueReadIndex];

    commandQueue[queueReadIndex] = "";

    queueReadIndex =
        (queueReadIndex + 1) % COMMAND_QUEUE_SIZE;

    queuedCommands--;

    return true;
}


// ============================================================
// MQTT MESSAGE CALLBACK
// ============================================================

/*
 * Handle a message received from the MQTT broker.
 *
 * The payload is copied into the command queue.
 * Radio transmission takes place later in loop().
 */
static void onMqttMessage(
    const char* topic,
    uint8_t* payload,
    unsigned int length)
{
    if (strcmp(topic, MQTT_TOPIC_TX) != 0)
    {
        return;
    }

    if (length == 0 ||
        length > BRIDGE_MAX_PACKET_SIZE)
    {
        Serial.println("[MQTT] Invalid command size");
        return;
    }

    String command;
    command.reserve(length + 1);

    for (unsigned int i = 0; i < length; i++)
    {
        command += static_cast<char>(payload[i]);
    }

    Serial.println();
    Serial.println("[MQTT] Command received");

    Serial.print("[MQTT] Payload: ");
    Serial.println(command);

    enqueueCommand(command);
}


// ============================================================
// WIFI INITIALISATION
// ============================================================

/*
 * Start WiFiManager and connect to the configured Wi-Fi network.
 *
 * WiFiManager stores Wi-Fi credentials in ESP32 nonvolatile
 * storage. They do not belong in secrets.h.
 */
static bool initialiseWiFi()
{
    Serial.println();
    Serial.println("[WIFI] Starting Wi-Fi configuration...");

    WiFi.mode(WIFI_STA);
    WiFi.setHostname(BRIDGE_HOSTNAME);

    wifiManager.setConfigPortalTimeout(180);
    wifiManager.setConnectTimeout(20);

    bool connected = wifiManager.autoConnect(
        BRIDGE_WIFI_AP_NAME
    );

    if (!connected)
    {
        Serial.println("[WIFI] Connection not available");
        Serial.println("[WIFI] LoRa will continue operating");
        return false;
    }

    Serial.println("[WIFI] Connected successfully");

    Serial.print("[WIFI] IP address: ");
    Serial.println(WiFi.localIP());

    return true;
}


// ============================================================
// MQTT INITIALISATION
// ============================================================

/*
 * Configure MQTT and register the Home Assistant callback.
 *
 * This does not require an active Wi-Fi connection.
 */

static bool initialiseMQTT()
{
    Serial.println();
    Serial.println("[MQTT] Configuring MQTT controller...");

    // Register the existing Home Assistant message handler.
    mqtt.setMessageCallback(onMqttMessage);

    // Send MQTT traffic information to the web monitor.
    mqtt.setTrafficCallback(
        [](const char* direction,
           const char* topic,
           const uint8_t* payload,
           unsigned int length,
           bool success)
        {
            webMonitor.addMqttEvent(
                direction,
                topic,
                payload,
                length,
                success
            );
        }
    );

    bool configured = mqtt.begin(
        MQTT_BROKER,
        MQTT_PORT,
        MQTT_CLIENT_ID,
        MQTT_USERNAME,
        MQTT_PASSWORD
    );

    if (!configured)
    {
        Serial.println("[MQTT] Configuration failed");
        return false;
    }

    mqttConfigured = true;

    Serial.println("[MQTT] Configuration complete");

    return true;
}



// ============================================================
// MQTT IP PUBLICATION
// ============================================================

/*
 * Publish the current bridge IP address to MQTT.
 *
 * Topic:
 * lorabridge/ip
 *
 * The IP is published again after each MQTT reconnection.
 * It is also published if the bridge obtains a different IP.
 */
static void publishBridgeIp(bool forcePublish = false)
{
    if (!mqtt.connected())
    {
        return;
    }

    String currentIp = WiFi.localIP().toString();

    if (currentIp == "0.0.0.0")
    {
        return;
    }

    if (!forcePublish && currentIp == lastPublishedIp)
    {
        return;
    }

    Serial.print("[MQTT] Publishing bridge IP: ");
    Serial.println(currentIp);

    if (mqtt.publish(MQTT_TOPIC_IP, currentIp.c_str()))
    {
        lastPublishedIp = currentIp;

        Serial.println("[MQTT] IP address published");
    }
    else
    {
        Serial.println("[MQTT] IP publication failed");
    }
}


// ============================================================
// MQTT CONNECTION
// ============================================================

/*
 * Connect to MQTT and subscribe to the Home Assistant
 * transmission topic.
 */
static void connectMQTT()
{
    if (WiFi.status() != WL_CONNECTED || !mqttConfigured)
    {
        return;
    }

    Serial.println("[MQTT] Connecting to broker...");

    if (!mqtt.connect())
    {
        Serial.println("[MQTT] Connection failed");
        return;
    }

    Serial.println("[MQTT] Connected successfully");

    if (mqtt.subscribe(MQTT_TOPIC_TX))
    {
        Serial.print("[MQTT] Subscribed to: ");
        Serial.println(MQTT_TOPIC_TX);
    }
    else
    {
        Serial.println("[MQTT] Subscription failed");
    }

    // Publish the IP after every successful MQTT connection.
    publishBridgeIp(true);

    // Inform MQTT that the bridge is online.
    mqtt.publish(MQTT_TOPIC_STATUS, "online");
}


// ============================================================
// OTA FIRMWARE UPDATES
// ============================================================

/*
 * Start the Arduino OTA service.
 *
 * OTA allows firmware to be uploaded over Wi-Fi without
 * connecting the USB cable.
 *
 * The OTA hostname is taken from Config.h:
 * LoraMqttBridgeA
 */
static void initialiseOTA()
{
    if (otaStarted || WiFi.status() != WL_CONNECTED)
    {
        return;
    }

    Serial.println();
    Serial.println("[OTA] Initialising wireless updates...");

    ArduinoOTA.setHostname(BRIDGE_HOSTNAME);

    // Report when a firmware upload begins.
    ArduinoOTA.onStart([]()
    {
        Serial.println("[OTA] Firmware update started");
    });

    // Report upload progress.
    ArduinoOTA.onProgress([](unsigned int progress,
                             unsigned int total)
    {
        unsigned int percentage =
            (progress * 100U) / total;

        Serial.printf("[OTA] Progress: %u%%\r", percentage);
    });

    // Report successful completion.
    ArduinoOTA.onEnd([]()
    {
        Serial.println();
        Serial.println("[OTA] Update completed");
    });

    // Report OTA errors.
    ArduinoOTA.onError([](ota_error_t error)
    {
        Serial.printf("[OTA] Error: %u\n", error);
    });

    ArduinoOTA.begin();

    otaStarted = true;

    Serial.println("[OTA] Wireless updates ready");
    Serial.print("[OTA] Hostname: ");
    Serial.println(BRIDGE_HOSTNAME);
}


// ============================================================
// NETWORK MAINTENANCE
// ============================================================

/*
 * Maintain Wi-Fi and MQTT connections.
 *
 * The radio and web monitor are independent of MQTT.
 */
static void updateNetwork()
{
    uint32_t now = millis();

    // --------------------------------------------------------
    // Wi-Fi reconnection
    // --------------------------------------------------------

    if (WiFi.status() != WL_CONNECTED)
    {
        if (now - lastWifiAttempt >= WIFI_RETRY_INTERVAL_MS)
        {
            lastWifiAttempt = now;

            Serial.println("[WIFI] Attempting reconnection");

            WiFi.reconnect();
        }

        return;
    }

    // --------------------------------------------------------
    // OTA initialisation
    // --------------------------------------------------------

    // Start OTA once Wi-Fi is connected.
    if (!otaStarted)
    {
        initialiseOTA();
    }

    // --------------------------------------------------------
    // MQTT reconnection
    // --------------------------------------------------------

    if (!mqtt.connected())
    {
        if (now - lastMqttAttempt >= MQTT_RETRY_INTERVAL_MS)
        {
            lastMqttAttempt = now;

            connectMQTT();
        }

        return;
    }

    // Allow PubSubClient to process incoming messages.
    mqtt.loop();

    // Detect a changed IP address.
    publishBridgeIp(false);
}


// ============================================================
// COMMAND TRANSMISSION
// ============================================================

/*
 * Transmit the oldest queued MQTT command over LoRa.
 *
 * The original JSON payload is sent unchanged in this stage.
 *
 * Each transmission attempt is also recorded by WebMonitor.
 * The current radio driver does not provide a TX RSSI or SNR,
 * so zero is used for those two fields on TX events.
 */
static void processCommandQueue()
{
    if (!radio.isReady() || queuedCommands == 0)
    {
        return;
    }

    String command;

    if (!dequeueCommand(command))
    {
        return;
    }

    Serial.println();
    Serial.println("[LORA TX] Sending Home Assistant command");

    Serial.print("[LORA TX] Payload: ");
    Serial.println(command);

    bool txSuccess = radio.transmit(command);
    webMonitor.addRadioEvent(
        "TX",
        command,
        0,
        0.0f,
        txSuccess
    );


    if (!txSuccess)
    {
        Serial.print("[LORA TX] Transmission failed. Error: ");
        Serial.println(radio.getLastError());

        // Retry and acknowledgement handling will be added
        // with the mesh command manager.
        return;
    }

    Serial.println("[LORA TX] Transmission successful");
}


// Publish a received LoRa mesh packet to the correct Home Assistant MQTT topic.
//
// ACK packets are published under the original destination node's name.
// The last node in the ACK path is the node that originally received
// the command. This is important when an ACK returns through a repeater.
//
// Other packets are published under the name of the node that transmitted them.
void publishReceivedPacketToMQTT(const String& packet)
{
    MeshMessage message;

    // Decode the received JSON packet.
    if (!meshDecodeMessage(packet, message))
    {
        Serial.println("[MQTT] Received LoRa packet is not a valid mesh message");
        return;
    }

    String topicNode;

    // ACK: use the last node in the original command route.
    if (message.type == MeshMessageType::ACK)
    {
        if (message.pathLength == 0)
        {
            Serial.println("[MQTT] ACK has no route path; cannot determine destination");
            return;
        }

        topicNode = message.path[message.pathLength - 1];

        Serial.print("[MQTT] ACK destination node: ");
        Serial.println(topicNode);
    }
    else
    {
        // Heartbeats, events and other packets use their transmitting node.
        topicNode = message.from;
    }

    // We need a node name to construct the MQTT topic.
    if (topicNode.length() == 0)
    {
        Serial.println("[MQTT] Cannot publish packet: node name is empty");
        return;
    }

    String topic;

    if (message.type == MeshMessageType::ACK)
    {
        topic = String(MQTT_TOPIC_ACK_PREFIX) + topicNode;
    }
    else
    {
        topic = String(MQTT_TOPIC_RX_PREFIX) + topicNode;
    }

    // Publish the original JSON packet without changing its contents.
    bool published = mqtt.publish(topic.c_str(), packet.c_str());

    Serial.print("[MQTT] ");
    Serial.print(published ? "Published: " : "Publish failed: ");
    Serial.println(topic);
}

// ============================================================
// BRIDGE IDENTITY ANNOUNCEMENT
// ============================================================

// Repeat the bridge announcement every 30 minutes.
static constexpr uint32_t BRIDGE_ANNOUNCEMENT_INTERVAL_MS =
    30UL * 60UL * 1000UL;

static uint32_t lastBridgeAnnouncement = 0;


/*
 * Broadcast the bridge identity to all mesh nodes.
 *
 * Nodes can recognise this message by checking:
 * - Message type: EVENT
 * - data.role: bridge
 * - data.event: bridge_announce
 *
 * The message uses the normal mesh JSON protocol.
 */
static void announceBridgeIdentity()
{
    if (!radio.isReady())
    {
        return;
    }

    MeshMessage message;

    message.type = MeshMessageType::EVENT;

    message.id =
        String(BRIDGE_NAME) +
        "-announce-" +
        String(millis());

    message.from = BRIDGE_NAME;
    message.origin = BRIDGE_NAME;
    message.to = "all";

    message.hops = 0;

    // The bridge is the first entry in the route.
    if (!meshAddPathNode(message, String(BRIDGE_NAME)))
    {
        Serial.println("[BRIDGE] Could not create announcement route");
        return;
    }

    // Explicitly identify this sender as a bridge.
    message.data["role"] = "bridge";
    message.data["event"] = "bridge_announce";

    String packet;

    if (!meshEncodeMessage(message, packet))
    {
        Serial.println("[BRIDGE] Could not encode identity announcement");
        return;
    }

    Serial.println("[BRIDGE] Broadcasting bridge identity");

    bool success = radio.transmit(packet);


    if (success)
    {
        Serial.println("[BRIDGE] Identity announcement sent");
        lastBridgeAnnouncement = millis();
    }
    else
    {
        Serial.print("[BRIDGE] Announcement failed. Error: ");
        Serial.println(radio.getLastError());

        // Avoid repeatedly retrying every loop iteration.
        lastBridgeAnnouncement = millis();
    }
}


/*
 * Send another identity announcement when its interval expires.
 */
static void updateBridgeAnnouncement()
{
    uint32_t now = millis();

    if (now - lastBridgeAnnouncement >=
        BRIDGE_ANNOUNCEMENT_INTERVAL_MS)
    {
        announceBridgeIdentity();
    }
}

// ============================================================
// RADIO RECEIVE HANDLER
// ============================================================

/*
 * Check for a received LoRa packet and print its details.
 *
 * The packet is recorded in the LoRa monitor and forwarded
 * to Home Assistant through MQTT.
 */
static void handleRadioReceive()
{
    String packet;

    int16_t rssi = 0;
    float snr = 0.0f;

    if (!radio.receive(packet, rssi, snr))
    {
        return;
    }

    Serial.println();
    Serial.println("----------------------------------------");
    Serial.println("[LORA RX] Packet received");

    Serial.print("[RX] Payload: ");
    Serial.println(packet);

    Serial.print("[RX] Length: ");
    Serial.println(packet.length());

    Serial.print("[RX] RSSI: ");
    Serial.print(rssi);
    Serial.println(" dBm");

    Serial.print("[RX] SNR: ");
    Serial.print(snr, 2);
    Serial.println(" dB");

    // Record the received packet in the LoRa web monitor.
    webMonitor.addRadioEvent(
        "RX",
        packet,
        rssi,
        snr,
        true
    );

    // Forward the packet to the appropriate MQTT topic.
    publishReceivedPacketToMQTT(packet);

    Serial.println("----------------------------------------");
}


// ============================================================
// SETUP
// ============================================================

/*
 * Initialise the bridge.
 *
 * Radio starts first. Wi-Fi and MQTT are then configured.
 * The web monitor is started as a separate module.
 */
void setup()
{
    Serial.begin(BRIDGE_SERIAL_BAUD);

    delay(1500);

    bool radioReady = initialiseRadio();
    
    if (!radioReady)
    {
        Serial.println("[SYSTEM] Radio unavailable");
        
        while (true)
        {
            delay(1000);
        }
    }
    
    announceBridgeIdentity();
    Serial.println();
    Serial.println("[SYSTEM] Starting network services");

    bool wifiReady = initialiseWiFi();

    // Start OTA immediately if Wi-Fi connected.
    if (wifiReady)
    {
        initialiseOTA();
    }
    // Configure Amsterdam local time and start NTP synchronisation.
    // NTP will synchronise when network access is available.
    timeManager.begin();    

    // Configure MQTT even if Wi-Fi is temporarily unavailable.
    initialiseMQTT();

    // Start the separate web monitoring module.
    webMonitor.begin();

    // Initialise the information shown on the monitor.
    updateWebMonitorStatus();

    lastWifiAttempt = millis();
    lastMqttAttempt = millis();

    if (wifiReady && mqttConfigured)
    {
        connectMQTT();
    }

    Serial.println();
    Serial.println("[SYSTEM] Bridge initialisation complete");
    Serial.println("[SYSTEM] LoRa reception active");
    Serial.println("[SYSTEM] MQTT command input configured");
    Serial.println("[SYSTEM] Web monitor configured");

    if (WiFi.status() == WL_CONNECTED)
    {
        Serial.print("[WEB] Open http://");
        Serial.print(WiFi.localIP());
        Serial.println("/");
    }

    Serial.println("========================================");
}


// ============================================================
// MAIN LOOP
// ============================================================

/*
 * Main bridge processing loop.
 *
 * Each service is handled independently:
 * - Wi-Fi and MQTT maintenance.
 * - OTA update handling.
 * - Web monitor requests and status.
 * - LoRa reception.
 * - Queued LoRa transmissions.
 */
void loop()
{
    updateNetwork();

    // Process incoming wireless firmware updates.
    if (otaStarted)
    {
        ArduinoOTA.handle();
    }

    // Process browser requests.
    webMonitor.update();

    // Refresh the status information displayed by the monitor.
    updateWebMonitorStatus();

    // Check for incoming LoRa packets.
    handleRadioReceive();

    // Transmit queued Home Assistant commands.
    processCommandQueue();

    updateBridgeAnnouncement();

    delay(2);
}
