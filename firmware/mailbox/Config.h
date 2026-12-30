#pragma once

#include <Arduino.h>

static constexpr char MAILBOX_NAME[] = "mailbox1";

static constexpr uint32_t MAILBOX_SERIAL_BAUD = 115200;
static constexpr uint32_t MAILBOX_HEARTBEAT_INTERVAL_MS = 60UL * 1000UL;
static constexpr uint32_t MAILBOX_ACK_TIMEOUT_MS = 10UL * 1000UL;
static constexpr uint32_t MAILBOX_SLEEP_MS = 30UL * 1000UL;

static constexpr float MAILBOX_RADIO_FREQUENCY_MHZ = 868.4f;
static constexpr float MAILBOX_RADIO_BANDWIDTH_KHZ = 125.0f;
static constexpr uint8_t MAILBOX_RADIO_SPREADING_FACTOR = 7;
static constexpr uint8_t MAILBOX_RADIO_CODING_RATE = 5;
static constexpr uint8_t MAILBOX_RADIO_SYNC_WORD = 0x12;
static constexpr uint16_t MAILBOX_RADIO_PREAMBLE_LENGTH = 8;
static constexpr int8_t MAILBOX_RADIO_OUTPUT_POWER_DBM = 14;
static constexpr float MAILBOX_RADIO_TCXO_VOLTAGE = 1.7f;

// PA0 is used unless the battery divider pin is changed for the
// specific Wio-E5 mailbox hardware revision.
static constexpr int MAILBOX_BATTERY_ADC_PIN = PA0;
static constexpr float MAILBOX_BATTERY_ADC_REFERENCE_MV = 3300.0f;
static constexpr float MAILBOX_BATTERY_DIVIDER_RATIO = 2.0f;
static constexpr uint8_t MAILBOX_BATTERY_SAMPLE_COUNT = 8;

static_assert(MAILBOX_NAME[0] != '\0', "MAILBOX_NAME must not be empty");
