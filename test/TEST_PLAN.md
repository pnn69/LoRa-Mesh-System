
# LoRa Mesh System — Test Plan

## 1. Purpose

This document describes the tests required to verify the shared
LoRa mesh protocol, message cache, routing system, radio hardware,
relay outputs and mailbox functionality.

It also records the tests completed during development.

A test is marked as completed only when its successful result
has been confirmed by a build result or hardware test.

## 2. Test hardware

- ESP32 TTGO T-Beam V1.0 bridge
- SeeedStudio Wio-E5 Mini node A — floor1
- SeeedStudio Wio-E5 Mini node B — planned upgraded node
- SeeedStudio Wio-E5 Mini node C — planned upgraded node
- Existing floor5 node — currently running legacy firmware
- Optional Wio-E5 mailbox — future development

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
- [ ] Initialise a router with a valid node name in a separate test.
- [ ] Reject processing before initialisation.
- [ ] Confirm the configured node name is returned.
- [ ] Enable repeater mode.
- [ ] Disable repeater mode.

### 5.2 Local delivery

- [x] Deliver a legacy command addressed to floor1.
- [x] Confirm the local command handler receives the command.
- [ ] Deliver an event addressed to the local node.
- [ ] Deliver a heartbeat addressed to the local node.
- [ ] Confirm the local node is added to the route path.
- [ ] Confirm a message returning to a node already in its path
      is rejected.

### 5.3 Repeater forwarding

- [x] Build the forwarding queue successfully.
- [x] Initialise the forwarding queue on floor1.
- [ ] Queue a message for forwarding.
- [ ] Apply the configured random forwarding delay.
- [ ] Forward a message not addressed to the local node.
- [ ] Confirm the local node is added to the route path.
- [ ] Confirm the hop count increases by one.
- [ ] Confirm the sender field is updated.
- [ ] Confirm forwarding is disabled when repeater mode is off.
- [ ] Confirm a message at the hop limit is not forwarded.
- [ ] Confirm a routing loop is rejected.
- [ ] Verify forwarding between two nodes running the new firmware.

Note: The existing floor5 node still runs legacy firmware.
Its forwarding behaviour does not verify the new ForwardQueue.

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
- [ ] Allow a failed forwarding attempt to be retried.
- [ ] Suppress forwarding after a successful transmission.
- [ ] Confirm duplicate handling does not prevent local ACK
      processing.

### 5.6 Reverse ACK routing

Use this example route:

bridge -> nodeA -> nodeB -> nodeC

- [x] Generate an accepted ACK after a valid relay command.
- [x] Transmit an ACK from floor1.
- [x] Confirm the bridge receives an ACK from floor1.
- [ ] Confirm nodeC can create an ACK addressed to nodeB.
- [ ] Confirm nodeB forwards the ACK to nodeA.
- [ ] Confirm nodeA forwards the ACK to the bridge.
- [ ] Confirm ack_pos decreases at each forwarding node.
- [ ] Confirm the sender field is updated at each forwarding node.
- [ ] Reject an ACK with an inconsistent sender and route.
- [ ] Ignore an ACK that is not addressed to the local node.
- [ ] Suppress an ACK that has already been forwarded successfully.

## 6. Radio integration tests

These tests connect the mesh router to the physical radio driver.

- [x] Initialise the Wio-E5 radio successfully.
- [x] Receive a LoRa packet at floor1.
- [x] Receive a command directly from the bridge.
- [x] Receive a legacy packet forwarded by the old floor5 node.
- [x] Transmit an ACK from floor1.
- [x] Confirm the bridge receives the ACK.
- [ ] Send a message through one node running the new firmware.
- [ ] Send a message through two nodes running the new firmware.
- [ ] Receive an ACK after multi-hop forwarding.
- [ ] Confirm a failed radio transmission does not mark a message
      as successfully forwarded.
- [ ] Confirm a successful forwarding transmission marks the
      message as forwarded.
- [ ] Confirm duplicate packets do not execute commands twice.

## 7. Relay tests

These tests use the relay controller and physical relay output.

- [x] Activate relay 1 using a valid pulse command.
- [x] Confirm the configured relay command is accepted.
- [x] Test a 0.25-second relay pulse.
- [x] Confirm duplicate commands do not activate the relay twice.
- [ ] Confirm the relay output is active HIGH during activation.
- [ ] Confirm the relay returns to inactive LOW.
- [ ] Reject a relay command on a node without relay hardware.
- [ ] Reject a relay pulse longer than the configured maximum.
- [ ] Confirm `on` activates the relay.
- [ ] Confirm `off` switches the relay off.
- [ ] Confirm the maximum activation timeout works.
- [ ] Test multiple relay channels independently.

## 8. Bridge and MQTT tests

- [x] Initialise the T-Beam SX1276 radio.
- [x] Connect the bridge to Wi-Fi.
- [x] Connect the bridge to MQTT.
- [x] Start the bridge web monitor.
- [x] Display received radio traffic.
- [x] Display RSSI and SNR.
- [x] Receive an ACK from floor1.
- [x] Display Amsterdam local timestamps.
- [x] Send a command from Home Assistant through `lorabridge/tx`.
- [x] Confirm the command reaches its destination node.
- [x] Confirm the ACK is published to `lorabridge/ack/<node>`.
- [x] Confirm node events are published to `lorabridge/rx/<node>`.
- [x] Verify bridge status publication.
- [x] Verify bridge OTA update.

## 9. Battery and mailbox tests

These tests require the mailbox firmware to be implemented.

- [ ] Wake the mailbox from sleep.
- [ ] Send a message.
- [ ] Wait for an acknowledgement.
- [ ] Return to sleep after successful delivery.
- [ ] Handle an acknowledgement timeout.
- [ ] Confirm battery voltage is reported correctly.
- [ ] Confirm the mailbox does not act as an always-on repeater.
- [ ] Verify Domoticz MQTT event publication.

## 10. Final acceptance criteria

The mesh system is ready for release only when:

- [ ] All protocol tests pass.
- [ ] All cache tests pass.
- [ ] All router tests pass.
- [ ] Reverse ACK routing works across multiple hops.
- [ ] Duplicate commands cannot execute twice within the
      supported duplicate-cache lifetime.
- [ ] Failed transmissions can be retried.
- [ ] Relay safety limits work.
- [ ] Mailbox sleep and wake behaviour works.
- [ ] Bridge MQTT command integration works.
- [ ] Domoticz integration works.
- [ ] All three PlatformIO firmware environments build successfully.

## 11. Test records

Record each significant test with:

- Test date
- Firmware version
- Hardware used
- Test name
- PASS or FAIL
- Observed behaviour
- Notes or corrective action

### Confirmed hardware test record

**Node:** floor1  
**Hardware:** SeeedStudio Wio-E5 Mini  
**Radio:** 868.4 MHz, SF7, 20 dBm

**Relay command test:**
- Received legacy JSON pulse command.
- Converted the packet to a mesh command.
- Accepted relay 1 pulse for 0.25 seconds.
- Transmitted an accepted ACK.

**Duplicate command test:**
- Received the same command again through floor5.
- Detected the duplicate.
- Did not execute the relay command again.
- Retransmitted the saved ACK.

**Bridge test:**
- Wi-Fi connected.
- MQTT connected.
- LoRa radio ready.
- ACK received from floor1.
- Web monitor displayed radio traffic, RSSI and SNR.
- Amsterdam local timestamps verified.

**Still pending:**
- Forwarding between two nodes running the new firmware.
- Multi-hop reverse ACK routing using the new firmware.
- Full Home Assistant command-to-ACK test.
- Mailbox firmware tests.
