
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

### Added — Wio-E5 node
- Wio-E5 STM32WL radio driver using RadioLib.
- Configurable radio parameters.
- TCXO power enable for the Wio-E5.
- Configurable node identity and repeater setting.
- Optional multi-channel relay controller.
- Relay commands: `pulse`, `on` and `off`.
- Maximum relay activation time of 60 seconds.
- LED event indication.
- Legacy JSON command compatibility.
- ACK generation and reverse-route handling.
- Non-blocking message forwarding.

### Added — ESP32 bridge
- TTGO T-Beam V1.0 SX1276 radio support.
- MQTT connectivity.
- Home Assistant command input through `lorabridge/tx`.
- MQTT message, ACK and status topics.
- WiFiManager configuration.
- ArduinoOTA support.
- Web-based bridge monitor.
- Radio traffic display with RSSI and SNR.
- NTP synchronisation.
- Amsterdam local timestamps in the web monitor.

### Configuration
- Bridge identity configured as `br1`.
- Node identities configured independently.
- Radio parameters centralised in configuration files.
- Wi-Fi credentials managed by WiFiManager.
- Secrets excluded from the public repository.

### Verified tests
- Wio-E5 radio initialisation.
- Node startup and mesh router initialisation.
- Relay pulse command on floor1.
- Duplicate command detection.
- Prevention of repeated relay activation.
- Saved ACK retransmission.
- ACK reception by the bridge.
- Bridge Wi-Fi and MQTT connectivity.
- Bridge web monitor operation.
- Amsterdam local timestamps.

### Pending tests
- Forwarding between two nodes running the new firmware.
- Reverse ACK routing across two upgraded nodes.
- Full Home Assistant-to-node command and acknowledgement test.
- Mailbox firmware and integration.

---

## Earlier development

### Initial project setup
- Created PlatformIO project with separate node, mailbox and bridge environments.
- Established common, node-specific and bridge-specific source directories.
- Added initial test plan.
- Established GitHub and SourceTree workflow.

