
#pragma once

/*
 * Config.h
 *
 * Central configuration for the TTGO T-Beam V1.0 bridge.
 *
 * Hardware:
 * - ESP32
 * - SX1276 LoRa radio
 * - GPS disabled
 * - PMU disabled
 *
 * Keep hardware and radio settings here so they can be
 * changed without modifying the radio driver.
 */

#include <Arduino.h>

// ============================================================
// BRIDGE IDENTITY
// ============================================================

static constexpr char BRIDGE_NAME[] = "br1";

// ============================================================
// WI-FI CONFIGURATION
// ============================================================

// Access point shown when Wi-Fi credentials need configuring.
static constexpr char BRIDGE_WIFI_AP_NAME[] = "LoRaBridge-Setup";

// Hostname used on the local network.
static constexpr char BRIDGE_HOSTNAME[] = "LoraMqttBridgeA";

// ============================================================
// MQTT CONFIGURATION
// ============================================================

static constexpr char MQTT_BROKER[] = "192.168.1.11";
static constexpr uint16_t MQTT_PORT = 1883;

static constexpr char MQTT_CLIENT_ID[] = "LoRaBridgeA";

// Home Assistant command input.
static constexpr char MQTT_TOPIC_TX[] = "lorabridge/tx";

// Node messages and acknowledgements.
static constexpr char MQTT_TOPIC_RX_PREFIX[] = "lorabridge/rx/";
static constexpr char MQTT_TOPIC_ACK_PREFIX[] = "lorabridge/ack/";

// Bridge status and IP address.
static constexpr char MQTT_TOPIC_STATUS[] = "lorabridge/status";
static constexpr char MQTT_TOPIC_IP[] = "lorabridge/ip";

// Reconnection interval.
static constexpr uint32_t MQTT_RECONNECT_INTERVAL_MS = 5000;


// ============================================================
// SERIAL
// ============================================================

static constexpr uint32_t BRIDGE_SERIAL_BAUD = 115200;

// ============================================================
// T-BEAM SX1276 SPI PINS
// ============================================================

static constexpr int PIN_LORA_SCK  = 5;
static constexpr int PIN_LORA_MISO = 19;
static constexpr int PIN_LORA_MOSI = 27;
static constexpr int PIN_LORA_CS   = 18;
static constexpr int PIN_LORA_RST  = 23;
static constexpr int PIN_LORA_DIO0 = 26;

// ============================================================
// RADIO CONFIGURATION
// ============================================================

static constexpr float BRIDGE_RADIO_FREQUENCY_MHZ = 868.4f;
static constexpr float BRIDGE_RADIO_BANDWIDTH_KHZ = 125.0f;

static constexpr uint8_t BRIDGE_RADIO_SPREADING_FACTOR = 7;
static constexpr uint8_t BRIDGE_RADIO_CODING_RATE = 5;

static constexpr uint8_t BRIDGE_RADIO_SYNC_WORD = 0x12;
static constexpr uint16_t BRIDGE_RADIO_PREAMBLE_LENGTH = 8;

// Configurable transmit power.
// Check the applicable regional radio regulations.
static constexpr int8_t BRIDGE_RADIO_TX_POWER_DBM = 20;

// Maximum application packet size.
static constexpr size_t BRIDGE_MAX_PACKET_SIZE = 240;

// ============================================================
// DIAGNOSTICS
// ============================================================

static constexpr bool BRIDGE_DEBUG = true;

// ============================================================
// CONFIGURATION CHECKS
// ============================================================

static_assert(
    BRIDGE_RADIO_SPREADING_FACTOR >= 6 &&
    BRIDGE_RADIO_SPREADING_FACTOR <= 12,
    "Invalid LoRa spreading factor"
);

static_assert(
    BRIDGE_RADIO_CODING_RATE >= 5 &&
    BRIDGE_RADIO_CODING_RATE <= 8,
    "Invalid LoRa coding rate"
);

static_assert(
    BRIDGE_MAX_PACKET_SIZE > 0 &&
    BRIDGE_MAX_PACKET_SIZE <= 240,
    "Invalid maximum packet size"
);
