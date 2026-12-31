# LoRa Mesh System — Test Plan

## 1. Purpose

This document describes the tests required to verify the shared
LoRa mesh protocol, message cache, routing system, radio hardware,
relay outputs and mailbox functionality.

It also records the tests completed during development.

A test is marked as completed only when its successful result
has been confirmed by a build result or hardware test.

## 2. Test hardware

- ESP32 TTGO T-Beam V1.0 bridge — br1
- Seeed Studio Wio-E5 Mini node A — floor1
- Seeed Studio Wio-E5 Mini node B — floor3
- Seeed Studio Wio-E5 Mini node C — floor5
- Optional Wio-E5 mailbox — future development

All regular mesh nodes use the same hardware configuration.
All regular mesh nodes have repeater mode enabled.
Mailbox modules will use separate firmware and will not act as
regular mesh repeaters.

## 3. Protocol tests

### 3.1 Message encoding

- [ ] Encode a valid COMMAND message.
- [ ] Encode a valid ACK message.
- [ ] Encode a HEARTBEAT message.
- [ ] Encode an EVENT message.
- [ ] Confirm the output is plain JSON.
- [ ] Confirm the JSON packet does not exceed 240 bytes.
- [ ] Confirm an invalid message is rejected.

### 3.2 Message decoding

- [x] Decode a valid legacy JSON command.
- [x] Convert a legacy command into a mesh message.
- [ ] Decode a valid COMMAND packet using the new protocol.
- [ ] Decode a valid ACK packet.
- [ ] Decode a HEARTBEAT packet.
- [ ] Decode an EVENT packet.
- [ ] Reject an empty packet.
- [ ] Reject malformed JSON.
- [ ] Reject a packet larger than 240 bytes.
- [ ] Reject an unsupported protocol version.
- [ ] Reject a packet with an unknown message type.
- [ ] Reject an ACK without ack_pos.
- [ ] Reject an ACK with an invalid route position.

### 3.3 Route path

- [ ] Add a node to an empty route.
- [ ] Add multiple different nodes.
- [ ] Reject an empty node name.
- [ ] Reject a duplicate node name.
- [ ] Reject a route exceeding the maximum path length.
- [ ] Detect a node already present in a route.

## 4. Message cache tests

- [x] Detect a duplicate command using its ID, origin and type.
- [x] Prevent an already-executed duplicate command from
      operating the relay again.
- [x] Save an ACK for a processed command.
- [x] Retrieve and retransmit a saved ACK.
- [ ] Add a new message.
- [ ] Find an existing message.
- [ ] Confirm different message IDs are treated separately.
- [ ] Confirm different origins are treated separately.
- [ ] Confirm different message types are treated separately.
- [ ] Mark a command as executed.
- [ ] Mark a message as forwarded.
- [ ] Mark an ACK as received.
- [ ] Confirm expired entries are removed.
- [ ] Confirm an unexecuted command is protected when selecting
      an entry for reuse.

## 5. Router tests

### 5.1 Initialisation

- [x] Initialise the floor1 mesh router successfully.
- [x] Confirm the configured node name is reported.
- [x] Confirm repeater mode is enabled on floor1.
- [x] Initialise the floor5 mesh router successfully.
- [x] Confirm the configured node name is reported on floor5.
- [x] Confirm repeater mode is enabled on floor5.
- [ ] Initialise a router with a valid node name in a separate test.
- [ ] Reject processing before initialisation.
- [ ] Confirm the configured node name is returned.
- [ ] Enable repeater mode.
- [ ] Disable repeater mode.

### 5.2 Local delivery

- [x] Deliver a legacy command addressed to floor1.
- [x] Confirm the local command handler receives the command.
- [x] Deliver a legacy command addressed to floor5.
- [x] Confirm the local command handler receives the command.
- [ ] Deliver an event addressed to the local node.
- [ ] Deliver a heartbeat addressed to the local node.
- [ ] Confirm the local node is added to the route path.
- [ ] Confirm a message returning to a node already in its path
      is rejected.

### 5.3 Repeater forwarding

- [x] Build the forwarding queue successfully.
- [x] Initialise the forwarding queue on floor1.
- [x] Initialise the forwarding queue on floor5.
- [x] Forward a command through floor3 to floor1.
- [x] Confirm multi-hop command delivery.
- [x] Confirm multi-hop ACK returns through floor3 to the bridge.
- [x] Confirm floor5 forwards commands addressed to floor1.
- [x] Confirm floor5 successfully transmits queued messages.
- [ ] Apply the configured random forwarding delay in a separate test.
- [ ] Confirm the local node is added to the route path.
- [ ] Confirm the hop count increases by one.
- [ ] Confirm the sender field is updated at each forwarding node.
- [ ] Confirm forwarding is disabled when repeater mode is off.
- [ ] Confirm a message at the hop limit is not forwarded.
- [ ] Confirm a routing loop is rejected.
- [ ] Verify forwarding between three upgraded nodes.

### 5.4 Broadcast messages

- [ ] Deliver a broadcast addressed to "all".
- [ ] Deliver a broadcast addressed to "broadcast".
- [ ] Forward broadcasts when repeater mode is enabled.
- [ ] Deliver broadcasts locally when repeater mode is disabled.
- [ ] Confirm a successfully forwarded duplicate is not forwarded
      again.

### 5.5 Duplicate handling

- [x] Detect a duplicate COMMAND message.
- [x] Prevent a duplicate command from executing twice.
- [x] Retransmit a saved ACK for a duplicate command.
- [x] Confirm floor5 detects a duplicate command received through
      another repeater.
- [x] Confirm floor5 does not execute the duplicate command again.
- [x] Confirm floor5 retransmits the saved ACK.
- [ ] Allow a failed forwarding attempt to be retried.
- [ ] Suppress forwarding after a successful transmission.
- [ ] Confirm duplicate handling does not prevent local ACK
      processing.

### 5.6 Reverse ACK routing

Use this example route:

bridge -> floor3 -> floor1

- [x] Generate an accepted ACK after a valid relay command.
- [x] Transmit an ACK from floor1.
- [x] Confirm the bridge receives an ACK from floor1.
- [x] Forward the ACK through floor3 to the bridge.
- [x] Confirm the ACK retains the original route path.
- [x] Confirm the bridge publishes the ACK under the original
      destination node's MQTT topic.
- [x] Confirm floor1's ACK is published to
      `lorabridge/ack/floor1`.
- [ ] Confirm ack_pos decreases at each forwarding node.
- [ ] Confirm the sender field is updated at each forwarding node.
- [ ] Reject an ACK with an inconsistent sender and route.
- [ ] Ignore an ACK that is not addressed to the local node.
- [ ] Suppress an ACK that has already been forwarded successfully.

## 6. Radio integration tests

These tests connect the mesh router to the physical radio driver.

- [x] Initialise the Wio-E5 radio successfully.
- [x] Receive a LoRa packet at floor1.
- [x] Receive a LoRa packet at floor5.
- [x] Receive a command directly from the bridge.
- [x] Receive a legacy packet forwarded by the old floor5 firmware
      during the transition.
- [x] Transmit an ACK from floor1.
- [x] Transmit an ACK from floor5.
- [x] Confirm the bridge receives the ACK.
- [x] Send a message through one node running the new firmware.
- [x] Send a message through two nodes running the new firmware.
- [x] Receive an ACK after multi-hop forwarding.
- [ ] Confirm the radio returns to receive mode after every transmission.
- [ ] Confirm radio reception recovers after a failed transmission.
- [ ] Confirm radio operation with all intended nodes using identical
      frequency and modulation settings.
- [ ] Test radio communication at the intended maximum operating range.

## 7. Relay controller tests

### 7.1 Relay configuration

- [x] Support up to four logical relay channels.
- [x] Separate logical relay numbers from physical GPIO pins.
- [x] Support configurable active and inactive output polarity.
- [x] Confirm relay configuration is centralised in node Config.h.
- [ ] Verify all configured relay GPIO pins on the actual hardware.
- [ ] Verify active-high relay operation.
- [ ] Verify active-low relay operation.

### 7.2 Relay commands

- [x] Execute a valid relay pulse command.
- [x] Execute a valid relay ON command.
- [x] Execute a valid relay OFF command.
- [x] Convert pulse duration from seconds to milliseconds.
- [x] Clamp pulse duration to the configured maximum.
- [x] Automatically switch an ON relay off after its safety timeout.
- [x] Prevent duplicate commands from operating a relay twice.
- [x] Confirm a successful relay command generates an ACK.
- [ ] Test all four relay channels on suitable hardware.
- [ ] Confirm invalid relay numbers are rejected.
- [ ] Confirm invalid commands are rejected.
- [ ] Confirm relay outputs are deactivated during shutdown or reset.
- [ ] Confirm relay outputs remain safe after a communication failure.

### 7.3 Physical relay tests

- [x] Confirm the floor1 physical relay operates.
- [x] Confirm the floor1 pulse command works through the mesh.
- [x] Confirm the floor1 relay physically activates for a 250 ms pulse.
- [x] Confirm the floor5 physical relay operates.
- [x] Confirm the floor5 pulse command works.
- [x] Confirm the floor5 relay accepts a 250 ms pulse command.
- [ ] Test the floor1 relay safety timeout.
- [ ] Test the floor5 relay safety timeout.
- [ ] Verify floor3 relay wiring and operation, if configured.

## 8. LED controller tests

- [x] Integrate the LED controller into the node firmware.
- [x] Configure the Wio-E5 onboard LED pin.
- [x] Configure active-low LED operation.
- [x] Implement the receive-other-message indication.
- [x] Implement the local-message indication.
- [x] Implement the successful-transmission indication.
- [ ] Confirm all LED patterns on the physical node.
- [ ] Confirm LED patterns do not block radio processing.
- [ ] Confirm the LED returns to the off state after each pattern.

## 9. Bridge integration tests

### 9.1 Radio and network

- [x] Initialise the ESP32 SX1276 radio.
- [x] Confirm the configured radio frequency and modulation settings.
- [x] Confirm the bridge returns to receive mode after transmission.
- [x] Start Wi-Fi using WiFiManager.
- [x] Start the bridge web monitor.
- [x] Start OTA updates.
- [x] Synchronise time using NTP.
- [x] Connect to the MQTT broker.
- [x] Subscribe to `lorabridge/tx`.

### 9.2 MQTT communication

- [x] Receive a command from `lorabridge/tx`.
- [x] Convert a legacy JSON command into a mesh message.
- [x] Transmit a mesh command over LoRa.
- [x] Publish received node messages to `lorabridge/rx/<node>`.
- [x] Publish ACK messages to `lorabridge/ack/<node>`.
- [x] Publish bridge status to `lorabridge/status`.
- [x] Publish the bridge IP to `lorabridge/ip`.
- [x] Display MQTT traffic in the web monitor.
- [ ] Test MQTT reconnection after broker disconnection.
- [ ] Test Wi-Fi reconnection after access point disconnection.
- [ ] Test MQTT command handling after reconnection.

### 9.3 Bridge identity

- [x] Configure the new bridge identity as `br1`.
- [x] Broadcast an explicit bridge identity announcement.
- [x] Confirm the announcement is transmitted after radio startup.
- [x] Configure periodic bridge identity announcements.
- [ ] Confirm a node learns the bridge identity from an announcement.
- [ ] Confirm a node retains the learned bridge identity.
- [ ] Confirm a node can learn a different bridge identity after
      receiving a valid announcement.
- [ ] Confirm invalid announcements do not change the learned identity.

## 10. Heartbeat and node monitoring tests

### 10.1 Node heartbeat

- [x] Configure the default bridge destination as `br1`.
- [x] Implement the HEARTBEAT message type.
- [x] Implement immediate heartbeat transmission after radio startup.
- [x] Configure periodic heartbeat transmission every 12 hours.
- [x] Implement a 60-second retry interval after a failed transmission.
- [x] Include the node identity in the heartbeat.
- [x] Include the online status in the heartbeat.
- [x] Include node uptime in seconds.
- [x] Confirm floor3 transmits a heartbeat after startup.
- [x] Confirm the bridge receives the floor3 heartbeat.
- [x] Confirm the bridge publishes the heartbeat to
      `lorabridge/rx/floor3`.
- [x] Confirm floor1 transmits a heartbeat after startup.
- [x] Confirm the bridge receives the floor1 heartbeat.
- [x] Confirm the bridge publishes the heartbeat to
      `lorabridge/rx/floor1`.
- [x] Confirm floor5 transmits a heartbeat after startup.
- [x] Confirm the bridge receives the floor5 heartbeat.
- [x] Confirm the bridge publishes the heartbeat to
      `lorabridge/rx/floor5`.

Observed floor3 heartbeat:

```json
{
  "v": 1,
  "type": "heartbeat",
  "id": "floor3-heartbeat-1096",
  "from": "floor3",
  "origin": "floor3",
  "to": "br1",
  "hops": 0,
  "status": "online",
  "count": 1,
  "path": ["floor3"]
}
```

### 10.2 Floor3 Home Assistant monitoring

**Test date:** 31-12-2026

- [x] Create `timer.floor_3_lora_timeout`.
- [x] Configure the timer duration to 13 hours.
- [x] Create `binary_sensor.floor_3_lora_online`.
- [x] Configure an automation listening to
      `lorabridge/rx/floor3`.
- [x] Configure the automation to recognise online heartbeats.
- [x] Configure the automation to recognise Floor3 ACK messages.
- [x] Confirm Home Assistant receives the Floor3 heartbeat through MQTT.
- [x] Confirm the Floor3 automation is triggered.
- [x] Confirm the automation starts `timer.floor_3_lora_timeout`.
- [x] Confirm the timer changes from idle to active.
- [x] Confirm the timer starts with 13 hours remaining.
- [x] Confirm `binary_sensor.floor_3_lora_online` reports `on`.
- [ ] Confirm the timer restarts after a subsequent heartbeat.
- [ ] Confirm the timer expires after 13 hours without a heartbeat.
- [ ] Confirm the online sensor changes to `off` after timeout.

**Verified timer result:**

- Entity: `timer.floor_3_lora_timeout`
- State: `active`
- Duration: `13:00:00`
- Remaining: `13:00:00`
- Last transition: `2026-12-31 18:01:40`

**Conclusion:**

The floor3 heartbeat-to-Home-Assistant communication path is
verified. The bridge receives the heartbeat, publishes it through
MQTT, and Home Assistant triggers the monitoring automation and
starts the 13-hour timeout timer.

### 10.3 Floor1 Home Assistant monitoring

- [x] Configure `timer.floor_1_lora_timeout`.
- [x] Configure `binary_sensor.floor_1_lora_online`.
- [x] Configure the Floor1 MQTT monitoring automation.
- [x] Monitor `lorabridge/rx/floor1`.
- [x] Monitor `lorabridge/ack/floor1`.
- [x] Confirm Floor1 ACK reception in Home Assistant.
- [x] Confirm the Floor1 connection indicator reports online.
- [ ] Confirm periodic Floor1 heartbeat reception using the updated firmware.
- [ ] Confirm offline detection after timeout.

### 10.4 Floor5 Home Assistant monitoring

- [x] Configure `timer.floor_5_lora_timeout`.
- [x] Configure `binary_sensor.floor_5_lora_online`.
- [x] Configure the Floor5 MQTT monitoring automation.
- [x] Monitor `lorabridge/rx/floor5`.
- [x] Confirm Floor5 heartbeat reception through MQTT.
- [x] Confirm the Floor5 monitoring automation.
- [x] Confirm the Floor5 online sensor reports online.
- [ ] Confirm periodic Floor5 heartbeat reception.
- [ ] Confirm offline detection after timeout.

### 10.5 Mailbox Home Assistant monitoring

- [x] Configure `timer.mailbox_lora_timeout`.
- [x] Configure `binary_sensor.mailbox_lora_online`.
- [x] Configure the mailbox MQTT monitoring automation.
- [ ] Confirm mailbox heartbeat reception.
- [ ] Confirm offline detection after timeout.

## 11. Mailbox tests

- [ ] Build the mailbox firmware.
- [ ] Initialise the mailbox radio.
- [ ] Initialise the mailbox controller.
- [ ] Confirm mailbox message reception.
- [ ] Confirm mailbox event transmission.
- [ ] Test battery voltage measurement.
- [ ] Verify battery voltage is published in MQTT.
- [ ] Verify battery monitoring in Home Assistant.
- [ ] Test power management.
- [ ] Test low-battery behaviour.
- [ ] Test mailbox heartbeat and online monitoring.
- [ ] Verify mailbox operation with the bridge.

## 12. Domoticz integration tests

- [x] Define the Domoticz MQTT action separately from mesh commands.
- [ ] Publish the door-open action to `domoticz/out`.
- [ ] Confirm Domoticz receives the expected JSON payload.
- [ ] Confirm the configured Domoticz device reacts correctly.
- [ ] Verify the Home Assistant mailbox automation.
- [ ] Verify the complete mailbox-to-Domoticz integration.

Expected Domoticz payload:

```json
{
  "idx": 12,
  "nvalue": 1
}
```

## 13. Build tests

- [x] Build the `wioe5_node` environment successfully.
- [x] Build the `tbeam_bridge` environment successfully.
- [ ] Build the `wioe5_mailbox` environment successfully.
- [ ] Confirm all environments build from a clean checkout.
- [ ] Record RAM and flash usage for all final firmware builds.
- [ ] Confirm no secrets are included in the repository.

Latest verified Floor1 Wio-E5 node build:

- Environment: `wioe5_node`
- Result: SUCCESS
- RAM: 6,728 bytes / 65,536 bytes (10.3%)
- Flash: 84,920 bytes / 262,144 bytes (32.4%)
- Build time: 5.70 seconds

Previous verified Wio-E5 node build:

- RAM: 6,728 bytes / 65,536 bytes (10.3%)
- Flash: 83,652 bytes / 262,144 bytes (31.9%)
- Build time: 6.31 seconds

## 14. OTA and recovery tests

### 14.1 ESP32 bridge

- [x] Configure OTA support for the ESP32 bridge.
- [x] Confirm bridge OTA hostname configuration.
- [ ] Perform a bridge OTA firmware update.
- [ ] Confirm bridge continues operating after OTA update.

### 14.2 Wio-E5 nodes

The current Wio-E5 node firmware does not implement OTA updates.
Normal firmware uploads to these nodes use USB and PlatformIO.

- [x] Confirm Floor1 firmware can be built for USB upload.
- [x] Confirm Floor1 firmware upload and operation.
- [x] Confirm Floor5 firmware upload and operation.
- [ ] Document the Wio-E5 USB firmware upload procedure.
- [ ] Document USB recovery procedure.
- [ ] Verify recovery using USB after an unsuccessful update.

## 15. Documentation and release tests

- [x] Create the project README.
- [x] Create the architecture documentation.
- [x] Create the message protocol documentation.
- [x] Create the hardware and wiring documentation.
- [x] Create the configuration documentation.
- [x] Create the troubleshooting documentation.
- [x] Create the reproduction prompt.
- [x] Create the project changelog.
- [ ] Verify documentation matches the final firmware.
- [ ] Update version numbers consistently.
- [ ] Complete the final test plan.
- [ ] Create a final Git release checkpoint.

## 16. Outstanding priorities

The following tasks should be completed in this order:

1. Verify Floor1 periodic heartbeat reception in Home Assistant.
2. Verify Floor3 timer restart after a subsequent heartbeat.
3. Verify automatic offline detection after timeout.
4. Verify periodic heartbeat transmission after 12 hours.
5. Verify forwarding between all three upgraded nodes.
6. Complete remaining protocol, cache and router tests.
7. Complete mailbox firmware and integration tests.
8. Perform final builds and release checks.

## 17. Test record

| Date | Component | Test | Result |
|---|---|---|---|
| 2026-12-31 | Floor1 | Multi-hop command delivery | PASSED |
| 2026-12-31 | Floor1 | Multi-hop ACK routing | PASSED |
| 2026-12-31 | Home Assistant | Floor1 ACK and online indication | PASSED |
| 2026-12-31 | Floor1 | Updated firmware build | PASSED |
| 2026-12-31 | Floor1 | Updated firmware upload | PASSED |
| 2026-12-31 | Floor1 | Legacy JSON command reception | PASSED |
| 2026-12-31 | Floor1 | Physical relay 1 pulse, 250 ms | PASSED |
| 2026-12-31 | Floor1 | ACK transmission after relay command | PASSED |
| 2026-12-31 | Bridge | MQTT web monitor | PASSED |
| 2026-12-31 | Bridge | Bridge identity announcement | PASSED |
| 2026-12-31 | Floor3 | Node firmware build | PASSED |
| 2026-12-31 | Floor3 | Initial heartbeat transmission | PASSED |
| 2026-12-31 | Bridge | Floor3 heartbeat MQTT publication | PASSED |
| 2026-12-31 | Home Assistant | Floor3 MQTT reception | PASSED |
| 2026-12-31 | Home Assistant | Floor3 monitoring automation | PASSED |
| 2026-12-31 | Home Assistant | Floor3 13-hour timer activation | PASSED |
| 2026-12-31 | Home Assistant | Floor3 online binary sensor | PASSED |
| 2026-12-31 | Floor5 | Updated firmware startup | PASSED |
| 2026-12-31 | Floor5 | LoRa radio initialisation | PASSED |
| 2026-12-31 | Floor5 | Relay 1 pulse command | PASSED |
| 2026-12-31 | Floor5 | ACK transmission | PASSED |
| 2026-12-31 | Floor5 | Repeater forwarding to floor1 | PASSED |
| 2026-12-31 | Floor5 | Duplicate command protection | PASSED |
| 2026-12-31 | Floor5 | Saved ACK retransmission | PASSED |
| 2026-12-31 | Floor5 | Initial heartbeat transmission | PASSED |
| 2026-12-31 | Bridge | Floor5 heartbeat MQTT publication | PASSED |
| 2026-12-31 | Home Assistant | Floor5 heartbeat monitoring | PASSED |
| 2026-12-31 | Home Assistant | Floor5 online sensor | PASSED |

---

End of test plan.