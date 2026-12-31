
# LoRa Mesh System

A modular LoRa mesh communication system built around the Seeed Wio-E5 (STM32WL) and ESP32 TTGO T-Beam V1.0.

The project provides wireless communication between nodes, relay control, message forwarding, acknowledgement routing and MQTT integration with Home Assistant.

The firmware is written in C++ using PlatformIO and Arduino. Source files use `.cpp` and `.h` files; no Arduino `.ino` files are used.

---

## 1. Project status

**Current milestone: Node and Bridge firmware integration**

| Component | Status |
|---|---|
| Common mesh protocol | Implemented |
| Message cache and duplicate protection | Implemented |
| Mesh router | Implemented |
| Forwarding queue | Implemented |
| Wio-E5 node firmware | Operational |
| Relay controller | Tested on hardware |
| Reverse ACK routing | Implemented |
| ESP32 T-Beam bridge | Operational |
| MQTT integration | Tested |
| OTA updates | Retained |
| Web monitor | Operational |
| Amsterdam timestamps | Verified |
| Mailbox firmware | Future development |
| Two upgraded nodes forwarding test | Pending |

The existing floor5 node still uses legacy firmware. New firmware supports legacy JSON command compatibility during the transition.

---

## 2. Hardware

### Mesh node

- Seeed Studio Wio-E5 Mini
- STM32WLE5JC
- Integrated LoRa radio
- Optional relay hardware
- Optional status LED

### Bridge

- TTGO T-Beam V1.0
- ESP32
- SX1276 LoRa radio
- Wi-Fi connection
- MQTT connection to the local broker

### Radio configuration

Default radio settings:

| Setting | Value |
|---|---|
| Frequency | 868.4 MHz |
| Bandwidth | 125 kHz |
| Spreading factor | 7 |
| Coding rate | 4/5 |
| Sync word | 0x12 |
| Preamble | 8 |
| Transmit power | 20 dBm |
| Maximum packet size | 240 bytes |

Radio settings are configurable independently for nodes and bridge.

---

## 3. Architecture

The project separates the common mesh protocol from the radio hardware drivers.

### Common firmware

Located in `firmware/common/`.

- `MeshProtocol.h/.cpp` — message structure, JSON encoding, decoding and validation.
- `MeshRouter.h/.cpp` — routing decisions, local delivery and repeater functionality.
- `MessageCache.h/.cpp` — duplicate detection and saved acknowledgement storage.
- `ForwardQueue.h/.cpp` — delayed forwarding and transmission retry scheduling.

### Node firmware

Located in `firmware/node/`.

- `main.cpp` — node application and integration.
- `Config.h` — node identity, radio, relay and LED configuration.
- `RadioDriver.h/.cpp` — Wio-E5 radio interface.
- `RelayController.h/.cpp` — configurable relay channels and safety timeout.
- `LedController.h/.cpp` — non-blocking LED event indication.

### Bridge firmware

Located in `firmware/bridge/`.

- `main.cpp` — bridge application.
- `Config.h` — bridge, radio and MQTT configuration.
- `RadioDriver.h/.cpp` — SX1276 radio interface.
- `MQTTController.h/.cpp` — MQTT communication.
- `WebMonitor.h/.cpp` — browser-based status and radio traffic monitor.
- `TimeManager.h/.cpp` — NTP synchronisation and local time configuration.
- `CommandManager.h/.cpp` — command management, if included in the current implementation.
- `MailboxHandler.h/.cpp` — mailbox integration, if included in the current implementation.

---

## 4. Mesh protocol

The mesh uses JSON packets.

Each message includes fields such as:

- `v` — protocol version.
- `type` — message type.
- `id` — message identifier.
- `from` — immediate sender.
- `origin` — original sender.
- `to` — destination.
- `hops` — forwarding hop count.
- `path` — route history.
- `cmd` — command.
- `data` — command parameters.

Message types include:

- COMMAND
- ACK
- HEARTBEAT
- EVENT

Protocol version: 1.

Maximum hops: 5.

Maximum path length: 10 nodes.

Maximum packet size: 240 bytes.

### Repeater operation

Any suitably configured node can act as a repeater.

Repeater operation is controlled independently of relay hardware.

Forwarding uses a random initial delay to reduce simultaneous transmissions. Failed transmissions remain queued for retry.

### Duplicate protection

Messages are identified using their ID, origin and type.

A duplicate command is not executed again. Instead, the node retransmits its previously saved acknowledgement where available.

The message cache is currently held in RAM and does not survive a reboot.

---

## 5. Relay control

Nodes can support up to four independently configured relay channels.

Supported commands:

| Command | Behaviour |
|---|---|
| `on` | Activate relay |
| `off` | Deactivate relay |
| `pulse` | Activate relay for a specified duration |

Relay activation has a configurable safety timeout. The default maximum activation time is 60 seconds.

The logical relay number is independent of the physical GPIO pin.

Example legacy command:

```json
{
  "to": "floor1",
  "id": 944,
  "cmd": "pulse",
  "relay": 1,
  "duration": 0.25
}
```

The duration is expressed in seconds.

---

## 6. Acknowledgements

Nodes generate ACK messages after processing commands.

ACK messages follow the original route in reverse.

The original bridge identity is retained as the ACK destination. Nodes do not require a fixed bridge identity.

ACK status:

- `accepted` — command validated and relay action accepted.
- `rejected` — command could not be accepted.

An accepted ACK does not prove that a physical contact or connected device has moved. It confirms that the firmware accepted the operation.

---

## 7. MQTT integration

The ESP32 bridge communicates with the MQTT broker.

Default broker:

`192.168.1.11:1883`

MQTT topics:

| Topic | Purpose |
|---|---|
| `lorabridge/tx` | Commands received from Home Assistant |
| `lorabridge/rx/<node>` | Messages received from nodes |
| `lorabridge/ack/<node>` | Acknowledgements |
| `lorabridge/status` | Bridge status |
| `lorabridge/ip` | Bridge IP address |

MQTT credentials are stored locally and must not be committed to GitHub.

Wi-Fi credentials are managed by WiFiManager and stored by the ESP32.

---

## 8. Bridge features

The bridge retains:

- Wi-FiManager configuration portal.
- Wi-Fi reconnection.
- MQTT reconnection.
- ArduinoOTA firmware updates.
- Web-based monitoring.
- Radio traffic history.
- RSSI and SNR reporting.
- NTP synchronisation.
- Amsterdam local timestamps.

Default configuration:

| Setting | Value |
|---|---|
| Bridge identity | `br1` |
| Wi-Fi AP | `LoRaBridge-Setup` |
| OTA hostname | `LoraMqttBridgeA` |
| Timezone | Amsterdam |
| Primary NTP | `nl.pool.ntp.org` |

---

## 9. Building the firmware

### Software requirements

- Windows 11
- Visual Studio Code
- PlatformIO extension
- Git
- SourceTree

### PlatformIO environments

The project currently contains:

| Environment | Hardware |
|---|---|
| `wioe5_node` | Wio-E5 mesh node |
| `wioe5_mailbox` | Wio-E5 mailbox (future development) |
| `tbeam_bridge` | ESP32 T-Beam bridge |

### Build node

Select `wioe5_node` in PlatformIO and click Build.

### Build bridge

Select `tbeam_bridge` in PlatformIO and click Build.

### Upload

Connect the appropriate board and select the correct PlatformIO environment before uploading.

For the T-Beam, check that the configured COM port matches the connected device.

---

## 10. Configuration

Node configuration is centralised in:

`firmware/node/Config.h`

Bridge configuration is centralised in:

`firmware/bridge/Config.h`

Do not commit real passwords or credentials.

Use a local secrets file and maintain an example file for other installations.

---

## 11. GitHub workflow

GitHub is the official source of project history.

SourceTree is used for:

- Reviewing changed files.
- Committing changes.
- Pushing changes.
- Pulling updates.

VS Code is used for editing source files.

PlatformIO is used for compiling and uploading firmware.

Build output and private credentials must not be committed.

---

## 12. Testing

See:

`test/TEST_PLAN.md`

Tests already performed include:

- Wio-E5 radio initialisation.
- Relay pulse command.
- Accepted ACK transmission.
- Duplicate command detection.
- Saved ACK retransmission.
- Bridge reception of ACK messages.
- MQTT and web monitor operation.
- Amsterdam timestamp verification.

Testing of forwarding and reverse ACK routing across two nodes running the new firmware remains pending.

---

## 13. Development roadmap

1. Complete and freeze node and bridge firmware.
2. Upgrade a second node and test mesh forwarding.
3. Verify reverse ACK routing through multiple new nodes.
4. Develop the mailbox firmware.
5. Integrate mailbox events with the bridge and Domoticz/Home Assistant.
6. Perform full-system testing.
7. Update final documentation and release notes.

---

## 14. Design principles

- Common mesh protocol independent of radio hardware.
- C++ source files only.
- Extensive code comments.
- Configurable node identities.
- Configurable radio parameters.
- Configurable relay channels.
- Non-blocking timing wherever practical.
- Duplicate command protection.
- Reliable forwarding and acknowledgement routing.
- GitHub as the authoritative source of project history.
