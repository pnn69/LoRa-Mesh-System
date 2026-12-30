
/*
 * main.cpp
 *
 * Initial T-Beam bridge radio test.
 *
 * This is deliberately not the complete bridge firmware.
 * It tests SX1276 initialisation, reception and transmission.
 *
 * Serial command:
 *   test
 *
 * Sends a legacy-compatible test command to floor1.
 */

#include <Arduino.h>

#include "Config.h"
#include "RadioDriver.h"

// ============================================================
// GLOBAL OBJECTS
// ============================================================

RadioDriver radio;

static uint32_t nextTestMessageId = 1;

static String serialInput;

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
static void initialiseRadio()
{
    Serial.println();
    Serial.println("========================================");
    Serial.println("       T-BEAM MESH BRIDGE TEST");
    Serial.println("========================================");

    Serial.print("[SYSTEM] Bridge name: ");
    Serial.println(BRIDGE_NAME);

    Serial.println("[RADIO] Initialising SX1276...");

    RadioConfig config = createRadioConfig();

    if (!radio.begin(config))
    {
        Serial.print("[RADIO] Initialisation failed. Error: ");
        Serial.println(radio.getLastError());

        Serial.println("[SYSTEM] Bridge cannot continue.");

        while (true)
        {
            delay(1000);
        }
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

    Serial.println("[SYSTEM] Bridge initialisation complete");
    Serial.println("[SYSTEM] Listening for LoRa packets");
    Serial.println("[SYSTEM] Type test to send a test command");
    Serial.println("========================================");
}

// ============================================================
// TRANSMIT TEST COMMAND
// ============================================================

/*
 * Send a legacy-compatible test command to floor1.
 *
 * The current node firmware can decode this JSON format.
 *
 * No physical relay should be connected during this test.
 * The current node firmware only decodes and routes commands.
 */
static void sendTestCommand()
{
    String packet;

    packet.reserve(120);

    packet =
        "{\"to\":\"floor1\","
        "\"id\":" + String(nextTestMessageId++) +
        ",\"cmd\":\"pulse\","
        "\"relay\":1,"
        "\"duration\":0.25}";

    Serial.println();
    Serial.println("[TX] Sending test command:");
    Serial.println(packet);

    if (!radio.transmit(packet))
    {
        Serial.print("[TX] Transmission failed. Error: ");
        Serial.println(radio.getLastError());
        return;
    }

    Serial.println("[TX] Transmission successful");
    Serial.println("[TX] Radio returned to receive mode");
}

// ============================================================
// SERIAL COMMAND HANDLER
// ============================================================

/*
 * Read a command from the Serial Monitor.
 *
 * Typing "test" sends one test packet to floor1.
 */
static void handleSerialInput()
{
    while (Serial.available())
    {
        char incoming = static_cast<char>(Serial.read());

        if (incoming == '\r')
        {
            continue;
        }

        if (incoming == '\n')
        {
            serialInput.trim();

            if (serialInput.equalsIgnoreCase("test"))
            {
                sendTestCommand();
            }
            else if (serialInput.length() > 0)
            {
                Serial.print("[SERIAL] Unknown command: ");
                Serial.println(serialInput);
                Serial.println("[SERIAL] Available command: test");
            }

            serialInput = "";
        }
        else if (serialInput.length() < 40)
        {
            serialInput += incoming;
        }
    }
}

// ============================================================
// RECEIVE HANDLER
// ============================================================

/*
 * Check whether the SX1276 has received a packet.
 *
 * Received payload and signal measurements are printed
 * for radio-link diagnostics.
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

    Serial.println("----------------------------------------");
}

// ============================================================
// SETUP
// ============================================================

void setup()
{
    Serial.begin(BRIDGE_SERIAL_BAUD);

    delay(1500);

    initialiseRadio();
}

// ============================================================
// MAIN LOOP
// ============================================================

void loop()
{
    handleSerialInput();

    handleRadioReceive();
}
