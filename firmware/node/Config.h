
#pragma once

/*
 * Config.h
 *
 * CENTRAL CONFIGURATION FOR ALL WIO-E5 MESH NODES.
 *
 * Change this file when configuring a new physical node.
 *
 * The firmware and common mesh components remain unchanged.
 */

#include <Arduino.h>
#include "RelayController.h"


// ============================================================
// 1. NODE IDENTITY
// ============================================================

static constexpr char NODE_NAME[] = "floor1";


// ============================================================
// 2. NODE FEATURES
// ============================================================

// Enable repeater functionality independently of relay hardware.
static constexpr bool NODE_ENABLE_REPEATER = true;


// ============================================================
// 3. RELAY CONFIGURATION
// ============================================================

/*
 * Maximum permitted activation time for each relay.
 *
 * Applies to both "on" and "pulse" commands.
 */
static constexpr uint32_t NODE_RELAY_MAX_PULSE_MS =
    60UL * 1000UL;


/*
 * Relay channel configuration.
 *
 * Fields:
 *   Logical relay number
 *   Physical GPIO pin
 *   Enabled
 *   Active HIGH
 *
 * Current configuration:
 *   Relay 1 -> D9
 *
 * To add another relay later, add another entry using
 * a verified, available GPIO pin on the selected board.
 *
 * Do not assume that arbitrary GPIO pins are safe to use
 * on the Wio-E5 Mini.
 */
static constexpr RelayChannelConfig NODE_RELAYS[] =
{
    { 1, D9, true, true }

    // Future example, after checking the board pinout:
    // { 2, D3, true, true },
    // { 3, D4, true, false }
};


/*
 * Number of configured relay entries.
 *
 * To create a node without relays:
 *
 * 1. Set NODE_RELAY_COUNT to 0.
 * 2. Leave the placeholder array entry unused.
 *
 * The relay controller will then initialise no GPIO outputs.
 */
static constexpr uint8_t NODE_RELAY_COUNT =
    sizeof(NODE_RELAYS) / sizeof(NODE_RELAYS[0]);


/*
 * Does this node have at least one configured relay?
 */
static constexpr bool NODE_HAS_RELAY =
    (NODE_RELAY_COUNT > 0);


// ============================================================
// 4. LORA RADIO CONFIGURATION
// ============================================================

static constexpr float NODE_RADIO_FREQUENCY_MHZ = 868.4f;

static constexpr float NODE_RADIO_BANDWIDTH_KHZ = 125.0f;

static constexpr uint8_t NODE_RADIO_SPREADING_FACTOR = 7;

static constexpr uint8_t NODE_RADIO_CODING_RATE = 5;

static constexpr uint8_t NODE_RADIO_SYNC_WORD = 0x12;

static constexpr uint16_t NODE_RADIO_PREAMBLE_LENGTH = 8;

static constexpr int8_t NODE_RADIO_OUTPUT_POWER_DBM = 20;

static constexpr float NODE_RADIO_TCXO_VOLTAGE = 0.0f;


// ============================================================
// 5. MESH CONFIGURATION
// ============================================================

static constexpr uint8_t NODE_MESH_MAX_HOPS = 5;

static constexpr uint8_t NODE_MESH_MAX_PATH_LENGTH = 10;

static constexpr size_t NODE_MESH_MAX_PACKET_SIZE = 240;

static constexpr char NODE_BROADCAST_ALL[] = "all";

static constexpr char NODE_BROADCAST_NAME[] = "broadcast";


// ============================================================
// 6. MESSAGE CACHE CONFIGURATION
// ============================================================

static constexpr uint8_t NODE_MESSAGE_CACHE_CAPACITY = 32;

static constexpr uint32_t NODE_MESSAGE_CACHE_EXPIRY_MS =
    15UL * 60UL * 1000UL;


// ============================================================
// 7. DEBUG CONFIGURATION
// ============================================================

static constexpr bool NODE_DEBUG_ENABLED = true;

static constexpr uint32_t NODE_SERIAL_BAUD = 115200;


// ============================================================
// 8. CONFIGURATION CHECKS
// ============================================================

static_assert(
    NODE_NAME[0] != '\0',
    "NODE_NAME must not be empty"
);

static_assert(
    NODE_RADIO_SPREADING_FACTOR >= 5 &&
    NODE_RADIO_SPREADING_FACTOR <= 12,
    "Invalid LoRa spreading factor"
);

static_assert(
    NODE_RADIO_CODING_RATE >= 5 &&
    NODE_RADIO_CODING_RATE <= 8,
    "Invalid LoRa coding rate"
);

static_assert(
    NODE_RADIO_OUTPUT_POWER_DBM > 0,
    "Radio output power must be positive"
);

static_assert(
    NODE_RELAY_MAX_PULSE_MS > 0,
    "Relay maximum activation time must be positive"
);

static_assert(
    NODE_MESH_MAX_HOPS > 0,
    "Mesh maximum hops must be positive"
);

static_assert(
    NODE_RELAY_COUNT <= RELAY_MAX_CHANNELS,
    "Too many relay channels configured"
);
