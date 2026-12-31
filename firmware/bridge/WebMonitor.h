
#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <time.h>

// -----------------------------------------------------------------------------
// WebMonitor
//
// Handles the bridge's web-based monitoring page.
//
// The monitor has its own HTTP server, status information and event history.
// The main firmware reports radio and network events to this class.
// -----------------------------------------------------------------------------

class WebMonitor
{
public:

    // Starts the HTTP server and registers the web page and API endpoints.
    void begin();

    // Processes incoming browser requests.
    // Call this regularly from the main loop().
    void update();

    // Updates the current Wi-Fi, MQTT and radio status information.
    void setSystemStatus(
        bool wifiConnected,
        const String& ipAddress,
        bool mqttConnected,
        bool radioReady,
        uint8_t queuedCommands,
        uint32_t uptimeSeconds,
        uint32_t freeHeap
    );

    // Records a received or transmitted radio packet in the event history.
    void addRadioEvent(
        const String& direction,
        const String& payload,
        int16_t rssi,
        float snr,
        bool transmissionSuccessful
    );

private:

    // Maximum number of radio events retained in memory.
    static constexpr uint8_t EVENT_HISTORY_SIZE = 20;

    // Data stored for one radio event.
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

    // HTTP server listening on port 80.
    WebServer server{80};

    // Current system status.
    bool wifiConnected = false;
    bool mqttConnected = false;
    bool radioReady = false;

    String ipAddress = "0.0.0.0";

    uint8_t queuedCommands = 0;
    uint32_t uptimeSeconds = 0;
    uint32_t freeHeap = 0;

    // Circular event-history buffer.
    RadioEvent events[EVENT_HISTORY_SIZE];

    uint8_t nextEventIndex = 0;
    uint8_t eventCount = 0;

    // Registers the available HTTP endpoints.
    void registerRoutes();

    // Serves the main monitoring page.
    void handleRoot();

    // Serves the current status and event history as JSON.
    void handleApiStatus();

    // Adds a new event to the circular history buffer.
    void storeEvent(const RadioEvent& event);

    // Extracts useful information from a JSON radio packet.
    void extractPacketInformation(
        RadioEvent& event,
        const String& payload
    );

    // Converts an event to JSON for the browser.
    void eventToJson(
        JsonObject output,
        const RadioEvent& event
    ) const;
};
