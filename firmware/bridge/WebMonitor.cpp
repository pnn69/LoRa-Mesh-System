
#include "WebMonitor.h"
#include "Config.h"

#include <WiFi.h>
#include <ArduinoJson.h>
#include <time.h>
#include <cstring>

// -----------------------------------------------------------------------------
// Navigation bar shared by the monitoring pages.
// -----------------------------------------------------------------------------

static const char NAVIGATION_HTML[] PROGMEM = R"rawliteral(
<div class="navigation">
    <a href="/">LoRa Monitor</a>
    <a href="/mqtt">MQTT Monitor</a>
</div>
)rawliteral";


// -----------------------------------------------------------------------------
// Existing LoRa monitor page.
// -----------------------------------------------------------------------------

static const char MONITOR_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta charset="UTF-8">
<title>LoRa Mesh Bridge Monitor</title>

<style>
body {
    font-family: Arial, sans-serif;
    background: #101820;
    color: #eeeeee;
    margin: 0;
    padding: 16px;
}
h1 { margin-top: 0; }
h2 {
    font-size: 19px;
    border-bottom: 1px solid #405060;
    padding-bottom: 8px;
}
.card {
    background: #1c2b36;
    border-radius: 8px;
    padding: 14px;
    margin-bottom: 14px;
}
.grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(145px, 1fr));
    gap: 10px;
}
.value {
    font-size: 20px;
    font-weight: bold;
    margin-top: 5px;
}
.label {
    color: #aab8c2;
    font-size: 13px;
}
.good { color: #42d392; }
.bad { color: #ff7777; }
table {
    width: 100%;
    border-collapse: collapse;
    font-size: 13px;
}
th, td {
    padding: 9px 7px;
    text-align: left;
    border-bottom: 1px solid #405060;
    vertical-align: top;
}
th { color: #9fc5df; }
pre {
    white-space: pre-wrap;
    overflow-wrap: anywhere;
    font-size: 12px;
    background: #101820;
    padding: 8px;
    border-radius: 5px;
}
.table-wrap { overflow-x: auto; }
.small { font-size: 12px; color: #aab8c2; }
.navigation {
    display: flex;
    gap: 10px;
    margin: 14px 0;
}
.navigation a, button {
    display: inline-block;
    background: #29475c;
    color: #ffffff;
    text-decoration: none;
    border: 0;
    border-radius: 6px;
    padding: 10px 14px;
    cursor: pointer;
    font-size: 14px;
}
.navigation a:hover, button:hover { background: #38617d; }
</style>
</head>

<body>

<h1>LoRa Mesh Bridge</h1>
<p class="small">Bridge monitoring and radio traffic</p>

<div class="navigation">
    <a href="/">LoRa Monitor</a>
    <a href="/mqtt">MQTT Monitor</a>
</div>

<div class="card">
    <h2>System status</h2>
    <div class="grid">
        <div><div class="label">Bridge</div><div class="value" id="bridge">-</div></div>
        <div><div class="label">IP address</div><div class="value" id="ip">-</div></div>
        <div><div class="label">Wi-Fi</div><div class="value" id="wifi">-</div></div>
        <div><div class="label">MQTT</div><div class="value" id="mqtt">-</div></div>
        <div><div class="label">LoRa radio</div><div class="value" id="radio">-</div></div>
        <div><div class="label">Commands waiting</div><div class="value" id="queue">-</div></div>
    </div>
</div>

<div class="card">
    <h2>Radio configuration</h2>
    <div class="grid">
        <div><div class="label">Frequency</div><div class="value" id="frequency">-</div></div>
        <div><div class="label">Bandwidth</div><div class="value" id="bandwidth">-</div></div>
        <div><div class="label">Spreading factor</div><div class="value" id="sf">-</div></div>
        <div><div class="label">Coding rate</div><div class="value" id="cr">-</div></div>
        <div><div class="label">Sync word</div><div class="value" id="sync">-</div></div>
        <div><div class="label">Transmit power</div><div class="value" id="power">-</div></div>
        <div><div class="label">Preamble length</div><div class="value" id="preamble">-</div></div>
    </div>
</div>

<div class="card">
    <h2>System information</h2>
    <div class="grid">
        <div><div class="label">Uptime</div><div class="value" id="uptime">-</div></div>
        <div><div class="label">Free heap</div><div class="value" id="heap">-</div></div>
    </div>
</div>

<div class="card">
    <h2>Recent radio traffic</h2>
    <div class="small">Most recent events first. Maximum 20 events. Times are Amsterdam local time.</div>
    <div class="table-wrap">
        <table>
            <thead>
                <tr>
                    <th>Time</th>
                    <th>Direction</th>
                    <th>From</th>
                    <th>To</th>
                    <th>Command / Type</th>
                    <th>ID</th>
                    <th>Route</th>
                    <th>RSSI</th>
                    <th>SNR</th>
                    <th>Status</th>
                    <th>Packet</th>
                </tr>
            </thead>
            <tbody id="events">
                <tr><td colspan="11">Waiting for radio events...</td></tr>
            </tbody>
        </table>
    </div>
</div>

<p class="small" id="updated">Waiting for status...</p>

<script>
function setStatus(id, value, good) {
    const element = document.getElementById(id);
    element.textContent = value;
    element.className = "value " + (good ? "good" : "bad");
}

function safeText(value) {
    return value === undefined || value === null ? "-" : String(value);
}

function formatUptime(seconds) {
    const days = Math.floor(seconds / 86400);
    const hours = Math.floor((seconds % 86400) / 3600);
    const minutes = Math.floor((seconds % 3600) / 60);
    const secs = seconds % 60;

    return days + "d " + hours + "h " + minutes + "m " + secs + "s";
}

async function refreshStatus() {
    try {
        const response = await fetch("/api/status");
        if (!response.ok) throw new Error("HTTP " + response.status);

        const data = await response.json();

        document.getElementById("bridge").textContent = safeText(data.bridge);
        document.getElementById("ip").textContent = safeText(data.ip);

        setStatus("wifi", data.wifi ? "Connected" : "Disconnected", data.wifi);
        setStatus("mqtt", data.mqtt ? "Connected" : "Disconnected", data.mqtt);
        setStatus("radio", data.radio ? "Ready" : "Not ready", data.radio);

        document.getElementById("queue").textContent = safeText(data.queue);

        document.getElementById("frequency").textContent = safeText(data.frequency) + " MHz";
        document.getElementById("bandwidth").textContent = safeText(data.bandwidth) + " kHz";
        document.getElementById("sf").textContent = safeText(data.spreadingFactor);
        document.getElementById("cr").textContent = safeText(data.codingRate);
        document.getElementById("sync").textContent = safeText(data.syncWord);
        document.getElementById("power").textContent = safeText(data.power) + " dBm";
        document.getElementById("preamble").textContent = safeText(data.preamble);

        document.getElementById("uptime").textContent = formatUptime(data.uptime);
        document.getElementById("heap").textContent =
            Math.round(data.freeHeap / 1024) + " KB";

        const tbody = document.getElementById("events");
        tbody.replaceChildren();

        if (!data.events || data.events.length === 0) {
            const row = document.createElement("tr");
            const cell = document.createElement("td");
            cell.colSpan = 11;
            cell.textContent = "No radio events recorded yet.";
            row.appendChild(cell);
            tbody.appendChild(row);
        } else {
            data.events.forEach(event => {
                const row = document.createElement("tr");

                [
                    event.time,
                    event.direction,
                    event.from,
                    event.to,
                    event.command,
                    event.id,
                    event.route,
                    event.rssi === null ? "N/A" : event.rssi + " dBm",
                    event.snr === null ? "N/A" : event.snr,
                    event.status
                ].forEach(value => {
                    const cell = document.createElement("td");
                    cell.textContent = safeText(value);
                    row.appendChild(cell);
                });

                const packetCell = document.createElement("td");
                const details = document.createElement("details");
                const summary = document.createElement("summary");
                summary.textContent = "View";

                const pre = document.createElement("pre");
                pre.textContent = safeText(event.payload);

                details.appendChild(summary);
                details.appendChild(pre);
                packetCell.appendChild(details);
                row.appendChild(packetCell);

                tbody.appendChild(row);
            });
        }

        document.getElementById("updated").textContent =
            "Last updated: " + safeText(data.localTime);

    } catch (error) {
        document.getElementById("updated").textContent =
            "Monitor update failed: " + error.message;
    }
}

refreshStatus();
setInterval(refreshStatus, 2000);
</script>

</body>
</html>
)rawliteral";


// -----------------------------------------------------------------------------
// MQTT monitor page.
// This page has its own history and does not modify the LoRa event history.
// -----------------------------------------------------------------------------

static const char MQTT_MONITOR_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta charset="UTF-8">
<title>MQTT Bridge Monitor</title>

<style>
body {
    font-family: Arial, sans-serif;
    background: #101820;
    color: #eeeeee;
    margin: 0;
    padding: 16px;
}
h1 { margin-top: 0; }
h2 {
    font-size: 19px;
    border-bottom: 1px solid #405060;
    padding-bottom: 8px;
}
.card {
    background: #1c2b36;
    border-radius: 8px;
    padding: 14px;
    margin-bottom: 14px;
}
.navigation {
    display: flex;
    gap: 10px;
    margin: 14px 0;
}
.navigation a, button {
    display: inline-block;
    background: #29475c;
    color: #ffffff;
    text-decoration: none;
    border: 0;
    border-radius: 6px;
    padding: 10px 14px;
    cursor: pointer;
    font-size: 14px;
}
.navigation a:hover, button:hover { background: #38617d; }
button.danger { background: #803b3b; }
button.danger:hover { background: #a64b4b; }
.good { color: #42d392; }
.bad { color: #ff7777; }
.small { font-size: 12px; color: #aab8c2; }
table {
    width: 100%;
    border-collapse: collapse;
    font-size: 13px;
}
th, td {
    padding: 9px 7px;
    text-align: left;
    border-bottom: 1px solid #405060;
    vertical-align: top;
}
th { color: #9fc5df; }
pre {
    white-space: pre-wrap;
    overflow-wrap: anywhere;
    font-size: 12px;
    background: #101820;
    padding: 8px;
    border-radius: 5px;
}
.table-wrap { overflow-x: auto; }
</style>
</head>

<body>

<h1>MQTT Bridge Monitor</h1>
<p class="small">MQTT messages received from and published by this bridge</p>

<div class="navigation">
    <a href="/">LoRa Monitor</a>
    <a href="/mqtt">MQTT Monitor</a>
</div>

<div class="card">
    <h2>MQTT status</h2>
    <p>
        Connection:
        <strong id="mqttStatus">Waiting...</strong>
    </p>
    <p class="small">
        Showing the latest 20 MQTT events. Times are Amsterdam local time.
        Payloads are limited to 160 characters in this history.
    </p>
</div>

<div class="card">
    <h2>Recent MQTT traffic</h2>
    <p>
        <button class="danger" onclick="clearLog()">Clear Log</button>
    </p>

    <div class="table-wrap">
        <table>
            <thead>
                <tr>
                    <th>Time</th>
                    <th>Direction</th>
                    <th>Topic</th>
                    <th>Status</th>
                    <th>Payload</th>
                </tr>
            </thead>
            <tbody id="mqttEvents">
                <tr><td colspan="5">Waiting for MQTT events...</td></tr>
            </tbody>
        </table>
    </div>
</div>

<p class="small" id="updated">Waiting for status...</p>

<script>
function safeText(value) {
    return value === undefined || value === null ? "-" : String(value);
}

async function refreshMqtt() {
    try {
        const response = await fetch("/api/mqtt");
        if (!response.ok) throw new Error("HTTP " + response.status);

        const data = await response.json();

        const status = document.getElementById("mqttStatus");
        status.textContent = data.connected ? "Connected" : "Disconnected";
        status.className = data.connected ? "good" : "bad";

        const tbody = document.getElementById("mqttEvents");
        tbody.replaceChildren();

        if (!data.events || data.events.length === 0) {
            const row = document.createElement("tr");
            const cell = document.createElement("td");
            cell.colSpan = 5;
            cell.textContent = "No MQTT events recorded yet.";
            row.appendChild(cell);
            tbody.appendChild(row);
        } else {
            data.events.forEach(event => {
                const row = document.createElement("tr");

                [
                    event.time,
                    event.direction,
                    event.topic,
                    event.status
                ].forEach(value => {
                    const cell = document.createElement("td");
                    cell.textContent = safeText(value);
                    row.appendChild(cell);
                });

                const payloadCell = document.createElement("td");
                const details = document.createElement("details");
                const summary = document.createElement("summary");
                summary.textContent = "View payload";

                const pre = document.createElement("pre");
                pre.textContent = safeText(event.payload);

                details.appendChild(summary);
                details.appendChild(pre);
                payloadCell.appendChild(details);
                row.appendChild(payloadCell);

                tbody.appendChild(row);
            });
        }

        document.getElementById("updated").textContent =
            "Last updated: " + safeText(data.localTime);

    } catch (error) {
        document.getElementById("updated").textContent =
            "Monitor update failed: " + error.message;
    }
}

async function clearLog() {
    if (!confirm("Clear the MQTT message history?")) return;

    try {
        const response = await fetch("/api/mqtt/clear", {
            method: "POST"
        });

        if (!response.ok) throw new Error("HTTP " + response.status);

        await refreshMqtt();
    } catch (error) {
        document.getElementById("updated").textContent =
            "Could not clear MQTT history: " + error.message;
    }
}

refreshMqtt();
setInterval(refreshMqtt, 2000);
</script>

</body>
</html>
)rawliteral";


// -----------------------------------------------------------------------------
// Starts the web monitor and registers its HTTP routes.
// -----------------------------------------------------------------------------

void WebMonitor::begin()
{
    registerRoutes();

    server.begin();

    Serial.println("[WEB] Web monitor started");
    Serial.println("[WEB] HTTP server listening on port 80");
}


// -----------------------------------------------------------------------------
// Processes incoming browser requests.
// Call this regularly from the bridge loop().
// -----------------------------------------------------------------------------

void WebMonitor::update()
{
    server.handleClient();
}


// -----------------------------------------------------------------------------
// Registers the LoRa page, MQTT page and their JSON APIs.
// -----------------------------------------------------------------------------

void WebMonitor::registerRoutes()
{
    server.on("/", HTTP_GET, [this]()
    {
        handleRoot();
    });

    server.on("/mqtt", HTTP_GET, [this]()
    {
        handleMqttPage();
    });

    server.on("/api/status", HTTP_GET, [this]()
    {
        handleApiStatus();
    });

    server.on("/api/mqtt", HTTP_GET, [this]()
    {
        handleApiMqtt();
    });

    server.on("/api/mqtt/clear", HTTP_POST, [this]()
    {
        nextMqttEventIndex = 0;
        mqttEventCount = 0;

        server.send(
            200,
            "application/json",
            "{\"success\":true}"
        );

        Serial.println("[WEB] MQTT event history cleared");
    });
}


// -----------------------------------------------------------------------------
// Sends the existing LoRa monitoring page to the browser.
// -----------------------------------------------------------------------------

void WebMonitor::handleRoot()
{
    server.send_P(200, "text/html", MONITOR_HTML);
}


// -----------------------------------------------------------------------------
// Sends the MQTT monitoring page to the browser.
// -----------------------------------------------------------------------------

void WebMonitor::handleMqttPage()
{
    server.send_P(200, "text/html", MQTT_MONITOR_HTML);
}


// -----------------------------------------------------------------------------
// Updates the current system status.
// -----------------------------------------------------------------------------

void WebMonitor::setSystemStatus(
    bool wifiConnectedValue,
    const String& ipAddressValue,
    bool mqttConnectedValue,
    bool radioReadyValue,
    uint8_t queuedCommandsValue,
    uint32_t uptimeSecondsValue,
    uint32_t freeHeapValue)
{
    wifiConnected = wifiConnectedValue;
    ipAddress = ipAddressValue;
    mqttConnected = mqttConnectedValue;
    radioReady = radioReadyValue;

    queuedCommands = queuedCommandsValue;
    uptimeSeconds = uptimeSecondsValue;
    freeHeap = freeHeapValue;
}


// -----------------------------------------------------------------------------
// Extracts useful information from a JSON radio packet.
// -----------------------------------------------------------------------------

void WebMonitor::extractPacketInformation(
    RadioEvent& event,
    const String& payload)
{
    JsonDocument document;

    DeserializationError error = deserializeJson(document, payload);

    if (error)
    {
        event.command = "Non-JSON packet";
        return;
    }

    event.messageId = document["id"].isNull()
        ? "-"
        : document["id"].as<String>();

    event.from = document["from"] | "";
    event.to = document["to"] | "";

    event.command = document["cmd"] | "";

    if (event.command.length() == 0)
    {
        event.command = document["type"] | "unknown";
    }

    JsonArrayConst path = document["path"].as<JsonArrayConst>();

    if (event.from.length() == 0 && !path.isNull() && path.size() > 0)
    {
        event.from = path[0].as<String>();
    }

    if (event.from.length() == 0 && event.direction == "TX")
    {
        event.from = BRIDGE_NAME;
    }

    for (JsonVariantConst item : path)
    {
        if (event.route.length() > 0)
        {
            event.route += " -> ";
        }

        event.route += item.as<String>();
    }

    if (event.route.length() == 0)
    {
        event.route = "-";
    }
}


// -----------------------------------------------------------------------------
// Adds a new event to the circular radio event-history buffer.
// -----------------------------------------------------------------------------

void WebMonitor::storeEvent(const RadioEvent& event)
{
    events[nextEventIndex] = event;

    nextEventIndex =
        (nextEventIndex + 1) % EVENT_HISTORY_SIZE;

    if (eventCount < EVENT_HISTORY_SIZE)
    {
        eventCount++;
    }
}


// -----------------------------------------------------------------------------
// Records a received or transmitted radio packet.
// -----------------------------------------------------------------------------

void WebMonitor::addRadioEvent(
    const String& direction,
    const String& payload,
    int16_t rssi,
    float snr,
    bool transmissionSuccessful)
{
    RadioEvent event;

    event.timestamp = time(nullptr);
    event.timestampValid = (event.timestamp >= 1704067200);

    event.direction = direction;
    event.rssi = rssi;
    event.snr = snr;
    event.payload = payload;

    extractPacketInformation(event, payload);

    if (direction == "TX")
    {
        event.status = transmissionSuccessful
            ? "TX successful"
            : "TX failed";
    }
    else
    {
        event.status = "Received";
    }

    storeEvent(event);
}


// -----------------------------------------------------------------------------
// Records an MQTT message in the separate MQTT event-history buffer.
//
// RX means the bridge received a message from the MQTT broker.
// TX means the bridge attempted to publish a message to the broker.
//
// Payloads are copied into a bounded String to limit memory use.
// -----------------------------------------------------------------------------

void WebMonitor::addMqttEvent(
    const char* direction,
    const char* topic,
    const uint8_t* payload,
    unsigned int length,
    bool success)
{
    MqttEvent event;

    event.timestamp = time(nullptr);
    event.timestampValid = (event.timestamp >= 1704067200);

    event.direction = (direction != nullptr)
        ? direction
        : "??";

    event.topic = (topic != nullptr)
        ? topic
        : "";

    unsigned int copyLength = length;

    if (copyLength > MQTT_PAYLOAD_LIMIT)
    {
        copyLength = MQTT_PAYLOAD_LIMIT;
    }

    if (payload != nullptr && copyLength > 0)
    {
        char payloadBuffer[MQTT_PAYLOAD_LIMIT + 1];

        memcpy(payloadBuffer, payload, copyLength);
        payloadBuffer[copyLength] = '\0';

        event.payload = payloadBuffer;

        if (length > MQTT_PAYLOAD_LIMIT)
        {
            event.payload += " ... [truncated]";
        }
    }
    else
    {
        event.payload = "";
    }

    if (event.direction == "RX")
    {
        event.status = "Received";
    }
    else
    {
        event.status = success
            ? "Published"
            : "Publish failed";
    }

    mqttEvents[nextMqttEventIndex] = event;

    nextMqttEventIndex =
        (nextMqttEventIndex + 1) % MQTT_HISTORY_SIZE;

    if (mqttEventCount < MQTT_HISTORY_SIZE)
    {
        mqttEventCount++;
    }
}


// -----------------------------------------------------------------------------
// Converts one stored LoRa event into a JSON object.
// -----------------------------------------------------------------------------

void WebMonitor::eventToJson(
    JsonObject output,
    const RadioEvent& event) const
{
    char timeBuffer[24];

    if (event.timestampValid)
    {
        struct tm localTimeInfo;

        if (localtime_r(&event.timestamp, &localTimeInfo) != nullptr)
        {
            strftime(
                timeBuffer,
                sizeof(timeBuffer),
                "%d-%m-%Y %H:%M:%S",
                &localTimeInfo
            );

            output["time"] = timeBuffer;
        }
        else
        {
            output["time"] = "Time unavailable";
        }
    }
    else
    {
        output["time"] = "Time not synced";
    }

    output["direction"] = event.direction;
    output["from"] = event.from;
    output["to"] = event.to;
    output["command"] = event.command;
    output["id"] = event.messageId;
    output["route"] = event.route;

    if (event.direction == "TX")
    {
        output["rssi"] = nullptr;
        output["snr"] = nullptr;
    }
    else
    {
        output["rssi"] = event.rssi;
        output["snr"] = event.snr;
    }

    output["status"] = event.status;
    output["payload"] = event.payload;
}


// -----------------------------------------------------------------------------
// Converts one stored MQTT event into a JSON object.
// -----------------------------------------------------------------------------

void WebMonitor::mqttEventToJson(
    JsonObject output,
    const MqttEvent& event) const
{
    char timeBuffer[24];

    if (event.timestampValid)
    {
        struct tm localTimeInfo;

        if (localtime_r(&event.timestamp, &localTimeInfo) != nullptr)
        {
            strftime(
                timeBuffer,
                sizeof(timeBuffer),
                "%d-%m-%Y %H:%M:%S",
                &localTimeInfo
            );

            output["time"] = timeBuffer;
        }
        else
        {
            output["time"] = "Time unavailable";
        }
    }
    else
    {
        output["time"] = "Time not synced";
    }

    output["direction"] = event.direction;
    output["topic"] = event.topic;
    output["status"] = event.status;
    output["payload"] = event.payload;
}


// -----------------------------------------------------------------------------
// Creates the JSON response for the existing LoRa monitor.
//
// Events are returned newest first.
// -----------------------------------------------------------------------------

void WebMonitor::handleApiStatus()
{
    JsonDocument document;

    document["bridge"] = BRIDGE_NAME;
    document["ip"] = ipAddress;

    document["wifi"] = wifiConnected;
    document["mqtt"] = mqttConnected;
    document["radio"] = radioReady;

    document["queue"] = queuedCommands;

    document["frequency"] = BRIDGE_RADIO_FREQUENCY_MHZ;
    document["bandwidth"] = BRIDGE_RADIO_BANDWIDTH_KHZ;
    document["spreadingFactor"] = BRIDGE_RADIO_SPREADING_FACTOR;
    document["codingRate"] = BRIDGE_RADIO_CODING_RATE;
    document["syncWord"] = BRIDGE_RADIO_SYNC_WORD;
    document["power"] = BRIDGE_RADIO_TX_POWER_DBM;
    document["preamble"] = BRIDGE_RADIO_PREAMBLE_LENGTH;

    document["uptime"] = uptimeSeconds;
    document["freeHeap"] = freeHeap;

    time_t now = time(nullptr);

    if (now >= 1704067200)
    {
        struct tm localTimeInfo;
        char timeBuffer[24];

        if (localtime_r(&now, &localTimeInfo) != nullptr)
        {
            strftime(
                timeBuffer,
                sizeof(timeBuffer),
                "%d-%m-%Y %H:%M:%S",
                &localTimeInfo
            );

            document["localTime"] = timeBuffer;
        }
        else
        {
            document["localTime"] = "Time unavailable";
        }
    }
    else
    {
        document["localTime"] = "Time not synced";
    }

    JsonArray eventArray = document["events"].to<JsonArray>();

    for (uint8_t i = 0; i < eventCount; i++)
    {
        int16_t index =
            (int16_t)nextEventIndex - 1 - (int16_t)i;

        while (index < 0)
        {
            index += EVENT_HISTORY_SIZE;
        }

        JsonObject eventObject = eventArray.add<JsonObject>();

        eventToJson(eventObject, events[index]);
    }

    String response;
    serializeJson(document, response);

    server.send(200, "application/json", response);
}


// -----------------------------------------------------------------------------
// Creates the JSON response for the MQTT monitor.
//
// Events are returned newest first. MQTT connection state is included.
// -----------------------------------------------------------------------------

void WebMonitor::handleApiMqtt()
{
    JsonDocument document;

    document["connected"] = mqttConnected;

    time_t now = time(nullptr);

    if (now >= 1704067200)
    {
        struct tm localTimeInfo;
        char timeBuffer[24];

        if (localtime_r(&now, &localTimeInfo) != nullptr)
        {
            strftime(
                timeBuffer,
                sizeof(timeBuffer),
                "%d-%m-%Y %H:%M:%S",
                &localTimeInfo
            );

            document["localTime"] = timeBuffer;
        }
        else
        {
            document["localTime"] = "Time unavailable";
        }
    }
    else
    {
        document["localTime"] = "Time not synced";
    }

    JsonArray eventArray = document["events"].to<JsonArray>();

    for (uint8_t i = 0; i < mqttEventCount; i++)
    {
        int16_t index =
            (int16_t)nextMqttEventIndex - 1 - (int16_t)i;

        while (index < 0)
        {
            index += MQTT_HISTORY_SIZE;
        }

        JsonObject eventObject = eventArray.add<JsonObject>();

        mqttEventToJson(eventObject, mqttEvents[index]);
    }

    String response;
    serializeJson(document, response);

    server.send(200, "application/json", response);
}
