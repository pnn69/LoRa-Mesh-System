# LoRa Mesh System

A modular LoRa mesh communication system built around the Seeed Studio Wio-E5 Mini (STM32WL) and ESP32 TTGO T-Beam V1.0.

The project provides wireless communication between nodes, relay control, message forwarding, acknowledgement routing, node heartbeat monitoring and MQTT integration with Home Assistant.

The firmware is written in C++ using PlatformIO and Arduino. Source files use `.cpp` and `.h` files; no Arduino `.ino` files are used.

---

## 1. Project status

**Current milestone: Three upgraded mesh nodes and bridge integration**

| Component | Status |
|---|---|
| Common mesh protocol | Implemented |
| Message cache and duplicate protection | Implemented |
| Mesh router | Implemented |
| Forwarding queue | Implemented |
| Wio-E5 node firmware | Operational |
| Floor1 node | Operational |
| Floor3 node | Operational |
| Floor5 node | Operational |
| Relay controller | Tested on Floor1 and Floor5 |
| Repeater forwarding | Tested |
| Reverse ACK routing | Implemented and tested |
| ESP32 T-Beam bridge | Operational |
| MQTT integration | Tested |
| Node heartbeat transmission | Implemented |
| Home Assistant monitoring | Tested on Floor3 and Floor5 |
| Bridge identity announcements | Implemented |
| OTA updates | Retained for ESP32 bridge |
| Web monitor | Operational |
| Amsterdam timestamps | Verified |
| Mailbox firmware | Future development |

All three regular mesh nodes have been upgraded to the common Wio-E5 mesh firmware.

All regular nodes operate as repeaters. Mailbox modules will use separate firmware and will not operate as regular mesh repeaters.

The firmware retains compatibility with legacy JSON commands during the transition.

---

## 2. Hardware

### Mesh nodes

- Seeed Studio Wio-E5 Mini
- STM32WLE5JC
- Integrated LoRa radio
- Optional relay hardware
- Onboard status LED

Current upgraded nodes:

| Node | Hardware | Repeater | Relay |
|---|---|---|---|
| floor1 | Wio-E5 Mini | Enabled | Relay 1 |
| floor3 | Wio-E5 Mini | Enabled | No relay configured |
| floor5 | Wio-E5 Mini | Enabled | Relay 1 |

### Standard relay configuration

The configured relay hardware on Floor1 and Floor5 uses:

| Setting | Value |
|---|---|
| Logical relay | 1 |
| GPIO | D9 |
| Polarity | Active-low |
| Maximum activation | 60 seconds |

The logical relay number is independent of the physical GPIO pin.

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

Wio-E5 and bridge radio parameters are configurable independently.

All currently upgraded regular nodes use matching radio settings.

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

The same regular node firmware is used for Floor1, Floor3 and Floor5. Hardware-specific and node-specific settings are centralised in `Config.h`.

### Bridge firmware

Located in `firmware/bridge/`.

- `main.cpp` — bridge application.
- `Config.h` — bridge, radio and MQTT configuration.
- `RadioDriver.h/.cpp` — SX1276 radio interface.
- `MQTTController.h/.cpp` — MQTT communication.
- `WebMonitor.h/.cpp` — browser-based status and radio traffic monitor.
- `TimeManager.h/.cpp` — NTP synchronisation and local time configuration.
- `MailboxHandler.h/.cpp` — mailbox integration.

### Mailbox firmware

Located in `firmware/mailbox/`.

The mailbox has a separate firmware environment and is intended for future development.

Mailbox functionality will include event transmission, battery monitoring and power management.

---

## 4. Mesh protocol

The mesh uses plain JSON packets.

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

Any suitably configured regular mesh node can act as a repeater.

Repeater operation is controlled independently of relay hardware.

All current regular mesh nodes have repeater mode enabled.

Mailbox modules are excluded from regular repeater operation.

Forwarding uses a random initial delay to reduce simultaneous transmissions. Failed transmissions remain queued for retry.

### Duplicate protection

Messages are identified using their ID, origin and type.

A duplicate command is not executed again. Instead, the node retransmits its previously saved acknowledgement where available.

This also protects against a command arriving through multiple radio paths.

The message cache is currently held in RAM and does not survive a reboot.

---

## 5. Relay control

Regular mesh nodes can support up to four independently configured relay channels.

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

Relay commands are validated before execution. Accepted commands generate an ACK.

---

## 6. Acknowledgements

Nodes generate ACK messages after processing commands.

ACK messages follow the original route in reverse.

The original bridge identity is retained as the ACK destination. Nodes do not require a fixed bridge identity.

ACK status:

- `accepted` — command validated and relay action accepted.
- `rejected` — command could not be accepted.

An accepted ACK does not prove that a physical contact or connected device has moved. It confirms that the firmware accepted the operation.

Saved ACK messages are used when a duplicate command is received.

---

## 7. Heartbeat and node monitoring

Regular mesh nodes send HEARTBEAT messages to the bridge.

Heartbeat configuration:

| Setting | Value |
|---|---|
| Initial transmission | After radio startup |
| Periodic interval | 12 hours |
| Retry after failed transmission | 60 seconds |
| Default bridge destination | `br1` |
| Online status | `online` |

Heartbeat messages include:

- Node identity.
- Message identifier.
- Protocol version.
- Online status.
- Uptime in seconds.

Nodes can learn the bridge identity from a valid explicit bridge identity announcement.

### MQTT heartbeat topics

Each node publishes its received messages through:

`lorabridge/rx/<node>`

Examples:

- `lorabridge/rx/floor1`
- `lorabridge/rx/floor3`
- `lorabridge/rx/floor5`

### Home Assistant monitoring

Home Assistant uses a timer for each node.

The timer is restarted when an appropriate online heartbeat or valid ACK is received.

Current monitoring entities:

| Node | Timer | Online sensor |
|---|---|---|
| Floor1 | `timer.floor_1_lora_timeout` | `binary_sensor.floor_1_lora_online` |
| Floor3 | `timer.floor_3_lora_timeout` | `binary_sensor.floor_3_lora_online` |
| Floor5 | `timer.floor_5_lora_timeout` | `binary_sensor.floor_5_lora_online` |

Configured timeout: 13 hours.

Initial heartbeat reception and online monitoring have been confirmed for Floor3 and Floor5. Floor1 ACK-based online monitoring has also been confirmed.

Periodic heartbeat timing and automatic offline detection still require extended testing.

---

## 8. MQTT integration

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

The bridge publishes heartbeat messages received from nodes to their respective RX topics.

---

## 9. Bridge features

The bridge retains:

- Wi-FiManager configuration portal.
- Wi-Fi reconnection.
- MQTT reconnection.
- ArduinoOTA firmware updates.
- Web-based monitoring.
- Radio traffic history.
- RSSI and SNR reporting.
- MQTT traffic monitoring.
- NTP synchronisation.
- Amsterdam local timestamps.
- Bridge identity announcement.
- Periodic bridge identity announcements.

Default configuration:

| Setting | Value |
|---|---|
| Bridge identity | `br1` |
| Wi-Fi AP | `LoRaBridge-Setup` |
| OTA hostname | `LoraMqttBridgeA` |
| Timezone | Amsterdam |
| Primary NTP | `nl.pool.ntp.org` |

OTA firmware updates are available for the ESP32 bridge.

The current Wio-E5 node firmware does not implement OTA. Normal node firmware uploads use USB and PlatformIO.

---

## 10. Building the firmware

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
| `wioe5_node` | Wio-E5 regular mesh node |
| `wioe5_mailbox` | Wio-E5 mailbox (future development) |
| `tbeam_bridge` | ESP32 T-Beam bridge |

### Build node

Select `wioe5_node` in PlatformIO and click Build.

### Build bridge

Select `tbeam_bridge` in PlatformIO and click Build.

### Build mailbox

Select `wioe5_mailbox` in PlatformIO when mailbox development is ready.

### Upload

Connect the appropriate board and select the correct PlatformIO environment before uploading.

For the Wio-E5 nodes, use USB.

For the T-Beam, check that the configured COM port matches the connected device.

---

## 11. Configuration

Regular node configuration is centralised in:

`firmware/node/Config.h`

Change the node identity when preparing firmware for another physical node.

Examples:

- `floor1`
- `floor3`
- `floor5`

Regular nodes should have repeater mode enabled.

Mailbox modules will use their own configuration and firmware.

Bridge configuration is centralised in:

`firmware/bridge/Config.h`

Do not commit real passwords or credentials.

Use a local secrets file and maintain an example file for other installations.

---

## 12. GitHub workflow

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

## 13. Testing

See:

`test/TEST_PLAN.md`

Tests already performed include:

- Wio-E5 radio initialisation.
- Node startup and mesh router initialisation.
- Legacy JSON command reception.
- Relay pulse commands on Floor1 and Floor5.
- Physical 250 ms relay pulse on Floor1.
- ACK transmission after relay commands.
- Multi-hop command forwarding.
- Duplicate command detection.
- Prevention of repeated relay activation.
- Saved ACK retransmission.
- Multi-hop ACK routing.
- Bridge reception of ACK messages.
- Floor5 repeater forwarding.
- Floor3 heartbeat transmission and MQTT publication.
- Floor5 heartbeat transmission and MQTT publication.
- Floor3 Home Assistant monitoring.
- Floor5 Home Assistant monitoring.
- Bridge Wi-Fi and MQTT connectivity.
- MQTT and web monitor operation.
- Bridge identity announcement.
- Amsterdam timestamp verification.

Remaining tests include:

- Periodic heartbeat operation over 12 hours.
- Home Assistant timer restart and automatic offline detection.
- Floor1 periodic heartbeat monitoring.
- Extended three-node forwarding tests.
- Radio maximum-range testing.
- Mailbox firmware and integration.

---

## 14. Development roadmap

1. Complete periodic heartbeat and offline detection tests.
2. Verify forwarding and routing across all three upgraded nodes.
3. Complete remaining protocol, cache and router tests.
4. Develop the mailbox firmware.
5. Integrate mailbox events with the bridge and Domoticz/Home Assistant.
6. Perform full-system testing.
7. Update final documentation and release notes.
8. Create a final Git release checkpoint.

---

## 15. Design principles

- Common mesh protocol independent of radio hardware.
- C++ source files only.
- Extensive code comments.
- Configurable node identities.
- Configurable radio parameters.
- Configurable relay channels.
- Non-blocking timing wherever practical.
- Duplicate command protection.
- Reliable forwarding and acknowledgement routing.
- Regular nodes act as repeaters.
- Mailbox modules use separate firmware.
- GitHub as the authoritative source of project history.