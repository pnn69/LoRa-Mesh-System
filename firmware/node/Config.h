
#pragma once

/*
 * Config.h
 *
 * CENTRAL CONFIGURATION FOR ALL WIO-E5 MESH NODES
 *
 * This is the main configuration file for the Wio-E5 firmware.
 *
 * When creating a new node, normally only this file needs
 * to be changed.
 *
 * The same firmware can be used for:
 * - Ordinary mesh nodes.
 * - Relay-equipped nodes.
 * - Nodes without relay hardware.
 * - Mesh repeaters.
 * - Nodes that do not act as repeaters.
 *
 * Radio hardware and mesh protocol implementation remain
 * independent of these configuration settings.
 */

#include <Arduino.h>


// ============================================================
// 1. NODE IDENTITY
// ============================================================

/*
 * Unique name for this node.
 *
 * Examples:
 *   "floor1"
 *   "floor2"
 *   "garage"
 *   "garden"
 *   "mailbox1"
 *
 * Every node in the mesh must have a unique name.
 */
static constexpr char NODE_NAME[] = "floor1";


// ============================================================
// 2. NODE FEATURES
// ============================================================

/*
 * Does this node have relay hardware connected?
 *
 * true  = relay hardware is installed.
 * false = no relay hardware is installed.
 *
 * A node without a relay can still communicate and
 * operate as a mesh repeater.
 */
static constexpr bool NODE_HAS_RELAY = true;


/*
 * Should this node forward messages for other nodes?
 *
 * true  = repeater functionality enabled.
 * false = only handle messages addressed to this node.
 *
 * Repeater functionality is independent of relay hardware.
 */
static constexpr bool NODE_ENABLE_REPEATER = true;


// ============================================================
// 3. RELAY CONFIGURATION
// ============================================================

/*
 * Relay output pin.
 *
 * Wio-E5 Mini:
 *   D9
 *
 * This pin is only initialised when NODE_HAS_RELAY is true.
 */
static constexpr uint32_t NODE_RELAY_PIN = D9;


/*
 * Relay output polarity.
 *
 * The current relay controller uses:
 *
 * HIGH = relay active.
 * LOW  = relay inactive.
 *
 * This setting documents the hardware configuration.
 */
static constexpr bool NODE_RELAY_ACTIVE_HIGH = true;


/*
 * Maximum permitted relay activation time.
 *
 * Default: 60 seconds.
 *
 * Commands requesting a longer activation time will
 * be limited by the relay controller.
 */
static constexpr uint32_t NODE_RELAY_MAX_PULSE_MS =
    60UL * 1000UL;


// ============================================================
// 4. LORA RADIO CONFIGURATION
// ============================================================

/*
 * Radio frequency in MHz.
 *
 * Initial agreed frequency:
 *   868.4 MHz
 *
 * Check the applicable regional frequency allocation
 * and transmission restrictions before operating.
 */
static constexpr float NODE_RADIO_FREQUENCY_MHZ = 868.4f;


/*
 * LoRa bandwidth in kHz.
 */
static constexpr float NODE_RADIO_BANDWIDTH_KHZ = 125.0f;


/*
 * LoRa spreading factor.
 *
 * Initial value: SF7.
 */
static constexpr uint8_t NODE_RADIO_SPREADING_FACTOR = 7;


/*
 * LoRa coding rate denominator.
 *
 * Value 5 represents coding rate 4/5.
 */
static constexpr uint8_t NODE_RADIO_CODING_RATE = 5;


/*
 * LoRa sync word.
 *
 * All nodes and the bridge must use the same value.
 */
static constexpr uint8_t NODE_RADIO_SYNC_WORD = 0x12;


/*
 * LoRa preamble length.
 */
static constexpr uint16_t NODE_RADIO_PREAMBLE_LENGTH = 8;


/*
 * Radio transmit power in dBm.
 *
 * Initial agreed node setting: 20 dBm.
 *
 * This must be checked against the board's hardware
 * capabilities and applicable regional radio regulations.
 *
 * Do not assume that 20 dBm is permitted in every
 * frequency band or operating condition.
 */
static constexpr int8_t NODE_RADIO_OUTPUT_POWER_DBM = 20;


/*
 * TCXO voltage.
 *
 * Zero means no external TCXO voltage is configured.
 */
static constexpr float NODE_RADIO_TCXO_VOLTAGE = 0.0f;


// ============================================================
// 5. MESH CONFIGURATION
// ============================================================

/*
 * Maximum number of hops a message may travel.
 *
 * This must agree with the shared mesh protocol.
 */
static constexpr uint8_t NODE_MESH_MAX_HOPS = 5;


/*
 * Maximum number of nodes recorded in a route path.
 *
 * This must agree with the shared mesh protocol.
 */
static constexpr uint8_t NODE_MESH_MAX_PATH_LENGTH = 10;


/*
 * Maximum size of a mesh packet.
 *
 * This must agree with the shared mesh protocol.
 */
static constexpr size_t NODE_MESH_MAX_PACKET_SIZE = 240;


/*
 * Broadcast destination names.
 *
 * Messages addressed to either name are treated as
 * broadcast messages by the mesh router.
 */
static constexpr char NODE_BROADCAST_ALL[] = "all";
static constexpr char NODE_BROADCAST_NAME[] = "broadcast";


// ============================================================
// 6. MESSAGE CACHE CONFIGURATION
// ============================================================

/*
 * Number of recently received messages tracked by the cache.
 *
 * Must agree with MessageCache.h.
 */
static constexpr uint8_t NODE_MESSAGE_CACHE_CAPACITY = 32;


/*
 * Message cache expiry time.
 *
 * Must agree with MessageCache.h.
 */
static constexpr uint32_t NODE_MESSAGE_CACHE_EXPIRY_MS =
    15UL * 60UL * 1000UL;


// ============================================================
// 7. DEBUG CONFIGURATION
// ============================================================

/*
 * Enable serial diagnostic output.
 *
 * true  = print diagnostic information.
 * false = suppress application diagnostic output.
 */
static constexpr bool NODE_DEBUG_ENABLED = true;


/*
 * Serial monitor speed.
 */
static constexpr uint32_t NODE_SERIAL_BAUD = 115200;


// ============================================================
// 8. CONFIGURATION CHECKS
// ============================================================

/*
 * These checks catch some invalid configurations at
 * compile time rather than during operation.
 */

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
    "Relay maximum pulse time must be positive"
);

static_assert(
    NODE_MESH_MAX_HOPS > 0,
    "Mesh maximum hops must be positive"
);
