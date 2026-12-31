# Changelog — LoRa Mesh System

All notable project changes are recorded here.

The project is under active development. Entries distinguish implemented functionality from tests that are still pending.

## [1.0.0] — 2026-12-31

### Added — Common mesh system
- Initial hardware-independent mesh protocol.
- JSON message encoding, decoding and validation.
- Message types: COMMAND, ACK, HEARTBEAT and EVENT.
- Message paths and hop counting.
- Mesh routing with local delivery and repeater support.
- Duplicate message detection using message ID, origin and type.
- Message cache with 32 entries and 15-minute expiry.
- Saved ACK support for duplicate commands.
- Forwarding queue with capacity of 8 messages.
- Randomised initial forwarding delay of 150–350 ms.
- Failed transmission retry interval of 3 seconds.
- Support for multiple upgraded nodes participating in the mesh.
- Explicit bridge identity announcements.
- Node bridge identity learning from valid announcements.

### Added — Wio-E5 node
- Wio-E5 STM32WL radio driver using RadioLib.
- Configurable radio parameters.
- TCXO power enable for the Wio-E5.
- Configurable node identity and repeater setting.
- Common firmware configuration for regular Wio-E5 mesh nodes.
- All regular mesh nodes configured as repeaters.
- Optional multi-channel relay controller.
- Relay commands: `pulse`, `on` and `off`.
- Maximum relay activation time of 60 seconds.
- LED event indication.
- Legacy JSON command compatibility.
- ACK generation and reverse-route handling.
- Non-blocking message forwarding.
- Immediate heartbeat transmission after radio startup.
- Periodic heartbeat interval of 12 hours.
- Heartbeat retry interval of 60 seconds after failed transmission.
- Heartbeat includes node identity, online status and uptime.
- Configurable heartbeat destination with default bridge identity `br1`.
- Duplicate command protection across multiple radio paths.

### Added — ESP32 bridge
- TTGO T-Beam V1.0 SX1276 radio support.
- MQTT connectivity.
- Home Assistant command input through `lorabridge/tx`.
- MQTT message, ACK and status topics.
- WiFiManager configuration.
- ArduinoOTA support.
- Web-based bridge monitor.
- Radio traffic display with RSSI and SNR.
- MQTT traffic display in the web monitor.
- NTP synchronisation.
- Amsterdam local timestamps in the web monitor.
- Bridge identity announcement after radio startup.
- Periodic bridge identity announcements.
- MQTT publication of node heartbeat messages.

### Configuration
- Bridge identity configured as `br1`.
- Node identities configured independently.
- Radio parameters centralised in configuration files.
- Wi-Fi credentials managed by WiFiManager.
- Secrets excluded from the public repository.
- Common Wio-E5 hardware configuration for floor1, floor3 and floor5.
- Relay configuration for floor1 and floor5:
  - Logical relay 1.
  - GPIO D9.
  - Active-low output.
  - Maximum activation time of 60 seconds.
- Regular mesh nodes use repeater mode.
- Mailbox firmware will use a separate configuration and operating mode.

### Verified tests — Common mesh and routing
- Wio-E5 radio initialisation.
- Node startup and mesh router initialisation.
- Forwarding queue initialisation.
- Legacy JSON command reception.
- Conversion of legacy commands into mesh messages.
- Multi-hop command delivery.
- Command forwarding through upgraded nodes.
- Duplicate command detection.
- Prevention of repeated relay activation.
- Saved ACK retransmission after duplicate command reception.
- ACK generation and transmission.
- Multi-hop ACK routing to the bridge.

### Verified tests — Floor1
- Updated common Wio-E5 firmware build.
- Firmware upload and startup.
- Legacy JSON command reception.
- Physical relay 1 operation.
- Physical relay activation for a 250 ms pulse.
- ACK transmission after relay command.
- Repeater forwarding.
- Heartbeat transmission to the bridge.
- Home Assistant connection indication through ACK monitoring.

### Verified tests — Floor3
- Updated Wio-E5 firmware build and upload.
- Node startup and radio initialisation.
- Initial heartbeat transmission.
- Bridge reception of the heartbeat.
- MQTT publication to `lorabridge/rx/floor3`.
- Home Assistant MQTT reception.
- Floor3 monitoring automation.
- Activation of `timer.floor_3_lora_timeout`.
- 13-hour monitoring timer.
- `binary_sensor.floor_3_lora_online` reports online.

### Verified tests — Floor5
- Upgrade from existing firmware to common Wio-E5 mesh firmware.
- Node startup and radio initialisation.
- Repeater mode enabled.
- Physical relay 1 command reception and operation.
- 250 ms pulse command accepted.
- ACK transmission after relay command.
- Forwarding of commands addressed to floor1.
- Duplicate command detection when receiving the same command through another node.
- Prevention of duplicate relay activation.
- Successful retransmission of a saved ACK.
- Initial heartbeat transmission to `br1`.
- Bridge reception of the heartbeat.
- MQTT publication to `lorabridge/rx/floor5`.
- Home Assistant heartbeat monitoring.
- Floor5 online sensor reports online.

### Verified tests — Bridge and MQTT
- Bridge Wi-Fi and MQTT connectivity.
- Bridge web monitor operation.
- MQTT command reception.
- LoRa command transmission.
- MQTT publication of received node messages.
- MQTT publication of ACK messages.
- MQTT status and IP publication.
- Bridge identity announcement.
- Floor3 heartbeat MQTT publication.
- Floor5 heartbeat MQTT publication.
- Amsterdam local timestamps.

### Pending tests
- Confirm periodic heartbeat transmission after 12 hours.
- Confirm Home Assistant timer restarts after subsequent heartbeats.
- Confirm automatic offline detection after the 13-hour timeout.
- Verify heartbeat monitoring for all regular nodes over an extended period.
- Verify bridge identity learning and retention on all nodes.
- Verify forwarding between all three upgraded nodes.
- Complete remaining protocol, cache and router tests.
- Test forwarding recovery after failed transmissions.
- Test radio operation at the intended maximum range.
- Test all configured relay safety behaviours.
- Test MQTT reconnection after broker disconnection.
- Test Wi-Fi reconnection after access point disconnection.
- Complete mailbox firmware and integration.
- Complete Domoticz integration.
- Perform final clean-checkout builds and release checks.

---

## Earlier development

### Initial project setup
- Created PlatformIO project with separate node, mailbox and bridge environments.
- Established common, node-specific and bridge-specific source directories.
- Added initial test plan.
- Established GitHub and SourceTree workflow.