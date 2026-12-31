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
- SeeedStudio Wio-E5 Mini node B — floor3
- SeeedStudio Wio-E5 Mini node C — planned upgraded node
- Existing floor5 node — legacy firmware / upgrade pending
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
- [x] Forward a command through floor3 to floor1.
- [x] Confirm multi-hop command delivery.
- [x] Confirm a multi-hop ACK returns through floor3 to the bridge.
- [ ] Apply the configured random forwarding delay in a separate test.
- [ ] Confirm the local node is added to the route path.
- [ ] Confirm the hop count increases by one.
- [ ] Confirm the sender field is updated at each forwarding node.
- [ ] Confirm forwarding is disabled when repeater mode is off.
- [ ] Confirm a message at the hop limit is not forwarded.
- [ ] Confirm a routing loop is rejected.
- [ ] Verify forwarding between three upgraded nodes.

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
- [x] Receive a command directly from the bridge.
- [x] Receive a legacy packet forwarded by the old floor5 node.
- [x] Transmit an ACK from floor1.
- [x] Confirm the bridge receives the ACK.
- [x] Send a message through one node running the new firmware.
- [x] Send a message through two nodes running the new firmware.
- [x] Receive an ACK after multi-hop forwarding.
- [ ] Confirm