
# REPRODUCTION PROMPT — LoRa Mesh System

You are continuing development of an existing LoRa mesh firmware project.

Your task is to understand the existing project, preserve working functionality, and continue development carefully without unnecessarily redesigning or breaking the system.

This document is the project handover and reproduction specification.

---

# 1. GENERAL PROJECT INFORMATION

Project name: LoRa Mesh System

Development environment:
- Windows 11
- Visual Studio Code
- PlatformIO
- Arduino framework
- C++
- GitHub
- SourceTree

GitHub is the authoritative source of project history.

SourceTree is used for commits, pushes and pulls.

VS Code is used for editing source files.

PlatformIO is used for compiling and uploading firmware.

## Important coding requirements

- Use C++ `.cpp` and `.h` files only.
- Do not create Arduino `.ino` files.
- Comment every function extensively.
- Explain important variables and configuration options.
- Provide complete files whenever practical.
- Do not provide disconnected code fragments without exact insertion instructions.
- Give instructions one step at a time.
- Never claim code has been tested unless an actual build or hardware test has been performed.
- Do not overwrite working files unnecessarily.
- Preserve the existing architecture and user-approved decisions.

The user prefers clear, precise instructions and complete copy-and-paste-ready files.

---

# 2. PROJECT OBJECTIVE

Build a modular LoRa mesh system consisting of:

1. An ESP32 LoRa bridge.
2. Multiple Wio-E5 LoRa mesh nodes.
3. Relay-controlled devices.
4. Mailbox nodes (future development).
5. Home Assistant integration through MQTT.
6. A web-based bridge monitor.
7. OTA firmware updates.

The system must allow nodes to communicate directly or through other nodes.

Any suitably configured node can operate as a repeater.

Repeater functionality must be independent of relay hardware.

The common mesh protocol must remain independent of the radio hardware so that other radio platforms can be added later.

---

# 3. HARDWARE

## 3.1 Bridge

TTGO T-Beam V1.0:
- ESP32
- SX1276 LoRa radio
- Wi-Fi
- MQTT
- OTA
- Web monitor

Confirmed radio GPIO assignments:

| Signal | GPIO |
|---|---:|
| SCK | 5 |
| MISO | 19 |
| MOSI | 27 |
| CS | 18 |
| RESET | 23 |
| DIO0 | 26 |

The bridge uses the VSPI bus.

Radio construction:

```cpp
SPIClass loraSPI(VSPI);

SX1276 radio = new Module(
    PIN_LORA_CS,
    PIN_LORA_DIO0,
    PIN_LORA_RST,
    RADIOLIB_NC,
    loraSPI
);
```

## 3.2 Mesh node

Seeed Studio Wio-E5 Mini:
- STM32WLE5JC
- Integrated LoRa radio
- Optional relay
- Status LED

The radio driver uses RadioLib STM32WLx.

The Wio-E5 requires its TCXO supply to be enabled.

The working initialisation includes:

```cpp
pinMode(PB0, OUTPUT);
digitalWrite(PB0, HIGH);
delay(10);
```

The configured TCXO voltage is:

```cpp
NODE_RADIO_TCXO_VOLTAGE = 1.7f
```

The Wio-E5 radio successfully initialised with this configuration.

## 3.3 Relay

The current floor1 configuration uses:
- Logical relay 1
- GPIO D9
- Active HIGH

Relay configuration is centralised in `firmware/node/Config.h`.

The relay controller supports up to four channels.

Maximum activation duration is 60 seconds by default.

---

# 4. RADIO CONFIGURATION

Default radio parameters:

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

The node and bridge radio parameters are configurable independently.

Do not change radio settings without a reason.

---

# 5. PROJECT ARCHITECTURE

The project separates common mesh logic from hardware-specific drivers.

Expected structure:

```text
LoRa-Mesh-System/
│
├── platformio.ini
├── README.md
├── CHANGELOG.md
├── REPRODUCTION_PROMPT.md
├── .gitignore
│
├── firmware/
│   ├── common/
│   │   ├── MeshProtocol.h
│   │   ├── MeshProtocol.cpp
│   │   ├── MeshRouter.h
│   │   ├── MeshRouter.cpp
│   │   ├── MessageCache.h
│   │   ├── MessageCache.cpp
│   │   ├── ForwardQueue.h
│   │   └── ForwardQueue.cpp
│   │
│   ├── node/
│   │   ├── main.cpp
│   │   ├── Config.h
│   │   ├── RadioDriver.h
│   │   ├── RadioDriver.cpp
│   │   ├── RelayController.h
│   │   ├── RelayController.cpp
│   │   ├── LedController.h
│   │   └── LedController.cpp
│   │
│   ├── bridge/
│   │   ├── main.cpp
│   │   ├── Config.h
│   │   ├── RadioDriver.h
│   │   ├── RadioDriver.cpp
│   │   ├── MQTTController.h
│   │   ├── MQTTController.cpp
│   │   ├── WebMonitor.h
│   │   ├── WebMonitor.cpp
│   │   ├── TimeManager.h
│   │   └── TimeManager.cpp
│   │
│   └── mailbox/
│       ├── main.cpp
│       ├── Config.h
│       ├── MailboxController.h
│       ├── MailboxController.cpp
│       ├── BatteryMonitor.h
│       ├── BatteryMonitor.cpp
│       ├── PowerManager.h
│       └── PowerManager.cpp
│
├── include/
│
├── docs/
│   ├── ARCHITECTURE.md
│   ├── MESSAGE_PROTOCOL.md
│   ├── HARDWARE_AND_WIRING.md
│   ├── CONFIGURATION.md
│   └── TROUBLESHOOTING.md
│
└── test/
    └── TEST_PLAN.md
```

This is the intended structure. Inspect the actual GitHub repository before assuming every listed file exists.

Do not invent missing files or APIs.

---

# 6. PLATFORMIO CONFIGURATION

The project uses these environments:

| Environment | Hardware |
|---|---|
| `wioe5_node` | Wio-E5 node |
| `wioe5_mailbox` | Wio-E5 mailbox |
| `tbeam_bridge` | ESP32 T-Beam |

The default environment is:

```ini
default_envs = wioe5_node
```

The project uses:

- RadioLib 7.8.1
- ArduinoJson 7.4.3
- PubSubClient 2.8 for the bridge
- WiFiManager 2.0.17 for the bridge

The PlatformIO source directory is `firmware`.

The include directory is `include`.

When building the bridge, explicitly select `tbeam_bridge`.

When building a node, select `wioe5_node`.

---

# 7. COMMON MESH PROTOCOL

The common protocol is implemented in:

- `MeshProtocol.h`
- `MeshProtocol.cpp`

The protocol uses JSON packets.

Protocol version: 1.

Maximum packet size: 240 bytes.

Maximum path length: 10.

Maximum hops: 5.

Message types:

- COMMAND
- ACK
- HEARTBEAT
- EVENT

Important message fields:

| Field | Meaning |
|---|---|
| `v` | Protocol version |
| `type` | Message type |
| `id` | Message identifier |
| `from` | Immediate sender |
| `origin` | Original sender |
| `to` | Destination |
| `hops` | Number of hops |
| `path` | Route history |
| `cmd` | Command |
| `status` | ACK status |
| `data` | Command parameters |
| `ack_pos` | Reverse ACK route position |

The protocol provides:
- JSON encoding
- JSON decoding
- Message validation
- Message type conversion
- Path management

Do not reintroduce RadioHead packet headers.

The new mesh protocol uses raw JSON packets.

---

# 8. MESH ROUTING

Implemented in:

- `MeshRouter.h`
- `MeshRouter.cpp`

A node can:
- Deliver a message locally.
- Forward a message.
- Deliver and forward a broadcast.
- Ignore irrelevant messages.
- Reject invalid messages.

The router checks:
- Message validity.
- Destination.
- Repeater configuration.
- Hop limits.
- Path length.
- Routing loops.
- Duplicate messages.

The router must only mark a message as forwarded after the radio driver confirms successful transmission.

This allows failed transmissions to be retried.

---

# 9. MESSAGE CACHE AND DUPLICATE PROTECTION

Implemented in:

- `MessageCache.h`
- `MessageCache.cpp`

Current cache configuration:

- Capacity: 32 entries.
- Expiry: 15 minutes.
- RAM only.

Messages are identified by:

- ID
- Origin
- Message type

An already-executed command must never operate the relay again.

Instead, the node should retransmit the saved ACK.

The cache currently does not survive a reboot.

Persistent deduplication can be considered in a future version, but do not implement it without discussing the storage and wear implications.

---

# 10. FORWARDING QUEUE

Implemented in:

- `ForwardQueue.h`
- `ForwardQueue.cpp`

Current configuration:

| Setting | Value |
|---|---:|
| Queue capacity | 8 |
| Initial delay | 150–350 ms |
| Retry interval | 3000 ms |

The queue:
- Holds encoded messages.
- Schedules initial transmission.
- Prevents duplicate queue entries.
- Retries failed transmissions.
- Removes successfully transmitted entries.

Forwarding is non-blocking.

Do not use long blocking delays in the mesh application.

---

# 11. NODE FIRMWARE

Main application:

`firmware/node/main.cpp`

Current features:

- Radio initialisation.
- Mesh router initialisation.
- Relay controller.
- LED controller.
- Legacy command compatibility.
- Legacy heartbeat recognition.
- Duplicate command protection.
- ACK generation.
- Saved ACK retransmission.
- Forwarding queue.
- Delayed forwarding.
- Retry handling.
- Reverse ACK forwarding.

## 11.1 Node configuration

Node settings are centralised in:

`firmware/node/Config.h`

Example identity:

```cpp
NODE_NAME = "floor1"
```

Example relay configuration:

```cpp
NODE_HAS_RELAY = true;

static constexpr RelayChannelConfig NODE_RELAYS[] =
{
    { 1, D9, true, true }
};
```

Repeater configuration:

```cpp
NODE_ENABLE_REPEATER = true;
```

Each node must have its own unique node name.

## 11.2 Relay commands

Supported commands:

- `pulse`
- `on`
- `off`

The relay number is logical and does not have to match the GPIO pin.

Pulse duration is expressed in seconds in the incoming legacy command and converted to milliseconds internally.

The maximum activation duration is limited by the relay controller.

## 11.3 LED indication

Implemented in:

- `LedController.h`
- `LedController.cpp`

The current floor1 LED configuration is:

```cpp
NODE_LED_PIN = PB5;
NODE_LED_ACTIVE_HIGH = false;
```

Current user-selected patterns:

| Event | Pattern |
|---|---|
| Other packet | 5 ms ON |
| Local packet | 300 ms ON |
| Successful transmission | 5 ms ON, 100 ms OFF, 5 ms ON |

LED events are queued and processed without blocking.

The user has identified the correct physical LED. Do not restart LED pin troubleshooting unless a new problem appears.

---

# 12. LEGACY COMPATIBILITY

An older bridge is still active during the transition.

Its bridge identity is:

```text
bridge
```

The new bridge identity is:

```text
br1
```

The old bridge sends JSON commands such as:

```json
{
  "to": "floor1",
  "id": 944,
  "cmd": "pulse",
  "relay": 1,
  "duration": 0.25
}
```

The new node firmware can convert this format into the new MeshMessage structure.

Legacy packets may already contain:
- `path`
- `hops`

Preserve those values when converting.

A direct legacy command starts with the legacy bridge identity as its origin and route.

The old floor5 node still runs legacy firmware.

The new firmware must coexist with it during the transition.

Do not require the user to switch off floor5.

The user intends to replace its old firmware later.

---

# 13. ACK ROUTING

ACK messages follow the original command route in reverse.

Example command path:

```text
br1 -> floor5 -> floor1
```

The ACK returns:

```text
floor1 -> floor5 -> br1
```

The ACK uses:

- Original command ID.
- Original command origin.
- Original route.
- `ack_pos` to identify the next node in the reverse path.

Each relay node validates the sender against the route before forwarding.

Nodes must not have a fixed bridge identity.

They learn the command origin and route the ACK back to that origin.

The mailbox is a special case and may have a fixed bridge destination configured separately.

ACK statuses:

- `accepted`
- `rejected`

An accepted ACK means the command was validated and the relay operation was accepted by firmware.

It does not prove that the physical relay contact or connected device moved.

---

# 14. BRIDGE FIRMWARE

Main application:

`firmware/bridge/main.cpp`

Hardware:

TTGO T-Beam V1.0.

Bridge identity:

```cpp
BRIDGE_NAME = "br1"
```

The bridge must preserve:
- WiFiManager
- MQTT
- ArduinoOTA
- Web monitor
- NTP
- LoRa radio communication

## 14.1 MQTT

Default broker:

```text
192.168.1.11
Port 1883
```

MQTT client ID:

```text
LoRaBridgeA
```

Topics:

| Topic | Purpose |
|---|---|
| `lorabridge/tx` | Commands from Home Assistant |
| `lorabridge/rx/<node>` | Node messages |
| `lorabridge/ack/<node>` | Node ACK messages |
| `lorabridge/status` | Bridge status |
| `lorabridge/ip` | Bridge IP |

The bridge receives commands from Home Assistant through MQTT.

Do not add a serial command interface for routine operation.

## 14.2 Wi-Fi

WiFiManager is used for Wi-Fi configuration.

Access point:

```text
LoRaBridge-Setup
```

Wi-Fi credentials are stored by WiFiManager in ESP32 nonvolatile storage.

Do not ask the user to put their Wi-Fi SSID or password into `secrets.h`.

## 14.3 OTA

OTA hostname:

```text
LoraMqttBridgeA
```

OTA updates are a permanent requirement.

USB upload remains available for recovery.

## 14.4 Web monitor

The web monitor is a permanent requirement.

It displays:
- Bridge status.
- Wi-Fi status.
- IP address.
- MQTT status.
- Radio status.
- Recent radio traffic.
- RSSI.
- SNR.
- Message information.
- Amsterdam local timestamps.

## 14.5 Time

Timezone:

```text
CET-1CEST,M3.5.0/2,M10.5.0/3
```

NTP servers:

```text
nl.pool.ntp.org
pool.ntp.org
```

Amsterdam timestamps have been verified in the bridge web monitor.

---

# 15. SECURITY AND SECRETS

Never commit real credentials.

Keep local secrets out of GitHub.

Provide a `secrets.example.h` template if required.

The Wi-Fi credentials are managed by WiFiManager, not by `secrets.h`.

Check `.gitignore` before committing.

Never overwrite or expose the user's real credentials.

---

# 16. TESTING COMPLETED

The following hardware tests have been reported successful.

## Node startup

- Wio-E5 radio initialises successfully.
- Frequency: 868.40 MHz.
- Spreading factor: 7.
- Transmit power: 20 dBm.
- Mesh router initialises.
- Forwarding queue initialises.
- Relay controller initialises.
- LED controller initialises.

## Relay command test

A legacy JSON pulse command was received.

Example:

```json
{
  "to": "floor1",
  "id": 944,
  "cmd": "pulse",
  "relay": 1,
  "duration": 0.25
}
```

Observed:
- Legacy packet converted.
- Command delivered locally.
- Duplicate status initially NO.
- Relay command accepted.
- ACK transmitted successfully.

## Duplicate test

The same command was received again through floor5.

Observed:
- Duplicate status YES.
- Relay was not activated again.
- Saved ACK was retransmitted successfully.

This confirms duplicate protection for this tested route.

## Bridge test

Observed:
- Wi-Fi connected.
- MQTT connected.
- LoRa radio ready.
- Bridge web monitor operational.
- ACK messages received by bridge.
- Radio traffic displayed in web monitor.
- RSSI and SNR displayed.
- Amsterdam timestamps verified.

## Important unverified test

A full forwarding test between two nodes running the new firmware is still pending.

The old floor5 firmware has forwarded legacy traffic during compatibility tests, but that does not verify the new ForwardQueue implementation across two upgraded nodes.

Do not claim this test has passed until it is performed.

---

# 17. CURRENT DEVELOPMENT STATUS

Current milestone:

Node and Bridge firmware integration.

The user considers the node and bridge development functionally complete, subject to final verification and documentation.

Next tasks:

1. Finish final node build.
2. Finish final bridge build if any bridge changes are made.
3. Commit and push the node and bridge firmware.
4. Update README.md.
5. Update CHANGELOG.md.
6. Update TEST_PLAN.md.
7. Test forwarding with a second upgraded node.
8. Start mailbox firmware development.

Do not start mailbox development until the user agrees.

---

# 18. FUTURE MAILBOX DEVELOPMENT

Mailbox firmware is planned but not yet complete.

Expected features:

- LoRa mesh communication.
- Mailbox event detection.
- Battery monitoring.
- Power management.
- Low-power operation.
- Event reporting to bridge.
- Domoticz/Home Assistant integration.

Domoticz action example:

```json
{
  "idx": 12,
  "nvalue": 1
}
```

The bridge should publish this action to:

```text
domoticz/out
```

The mailbox bridge destination should be configurable.

Do not confuse mailbox events with relay commands.

---

# 19. HOW TO CONTINUE DEVELOPMENT

When continuing this project:

1. Inspect the actual repository and current Git state.
2. Read this file and README.md.
3. Inspect the existing PlatformIO configuration.
4. Inspect the relevant source files before proposing changes.
5. Preserve working code.
6. Explain what will change and why.
7. Provide complete replacement files whenever practical.
8. Give one step at a time.
9. Ask the user to build before moving to the next stage.
10. Do not claim hardware tests passed without user confirmation.
11. Keep GitHub documentation synchronised with the actual firmware.
12. Update the changelog after meaningful milestones.

Do not assume the documented file structure is identical to the actual repository. Inspect it.

Do not invent missing implementations or pretend that future components are complete.

---

# 20. FINAL PROJECT PRINCIPLES

The following decisions must be preserved:

- Common mesh logic is hardware independent.
- Nodes can act as repeaters.
- Relay hardware is optional.
- Any bridge can originate commands.
- ACKs return to the actual command origin.
- Duplicate commands must not operate relays twice.
- Forwarding must use a queue and retry mechanism.
- Wi-Fi credentials are managed by WiFiManager.
- OTA is permanent.
- The web monitor is permanent.
- Home Assistant sends commands through MQTT.
- Source code uses `.cpp` and `.h` files only.
- Extensive function comments are required.
- GitHub is the official project history.
- Do not break working functionality for unnecessary redesigns.

**Start by inspecting the repository and confirming its actual state. Do not immediately rewrite the firmware.**
