
# LoRa Mesh System — Test Plan

## 1. Purpose

This document describes the tests required to verify the shared
LoRa mesh protocol, message cache and routing system.

The tests must pass before the mesh router is connected to
the radio hardware and physical relay outputs.

## 2. Test hardware

- ESP32 TTGO T-Beam V1.0 bridge
- SeeedStudio Wio-E5 Mini node A
- SeeedStudio Wio-E5 Mini node B
- SeeedStudio Wio-E5 Mini node C
- Optional Wio-E5 mailbox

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

- [ ] Decode a valid COMMAND packet.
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

- [ ] Add a new message.
- [ ] Find an existing message.
- [ ] Detect a duplicate message.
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

- [ ] Initialise a router with a valid node name.
- [ ] Reject processing before initialisation.
- [ ] Confirm the configured node name is returned.
- [ ] Enable repeater mode.
- [ ] Disable repeater mode.

### 5.2 Local delivery

- [ ] Deliver a command addressed to the local node.
- [ ] Deliver an event addressed to the local node.
- [ ] Deliver a heartbeat addressed to the local node.
- [ ] Confirm the local node is added to the route path.
- [ ] Confirm a message returning to a node already in its path
      is rejected.

### 5.3 Repeater forwarding

- [ ] Forward a message not addressed to the local node.
- [ ] Confirm the local node is added to the route path.
- [ ] Confirm the hop count increases by one.
- [ ] Confirm the sender field is updated.
- [ ] Confirm forwarding is disabled when repeater mode is off.
- [ ] Confirm a message at the hop limit is not forwarded.
- [ ] Confirm a routing loop is rejected.

### 5.4 Broadcast messages

- [ ] Deliver a broadcast addressed to "all".
- [ ] Deliver a broadcast addressed to "broadcast".
- [ ] Forward broadcasts when repeater mode is enabled.
- [ ] Deliver broadcasts locally when repeater mode is disabled.
- [ ] Confirm a successfully forwarded duplicate is not forwarded
      again.

### 5.5 Duplicate handling

- [ ] Detect a duplicate COMMAND message.
- [ ] Prevent a duplicate command from executing twice.
- [ ] Allow a failed forwarding attempt to be retried.
- [ ] Suppress forwarding after a successful transmission.
- [ ] Confirm duplicate handling does not prevent local ACK
      processing.

### 5.6 Reverse ACK routing

Use this example route:

bridge -> nodeA -> nodeB -> nodeC

- [ ] Confirm nodeC can create an ACK addressed to nodeB.
- [ ] Confirm nodeB forwards the ACK to nodeA.
- [ ] Confirm nodeA forwards the ACK to the bridge.
- [ ] Confirm ack_pos decreases at each forwarding node.
- [ ] Confirm the sender field is updated at each forwarding node.
- [ ] Reject an ACK with an inconsistent sender and route.
- [ ] Ignore an ACK that is not addressed to the local node.
- [ ] Suppress an ACK that has already been forwarded successfully.

## 6. Radio integration tests

These tests require the router to be connected to the radio driver.

- [ ] Send a message from the bridge to a directly connected node.
- [ ] Send a message through one repeater.
- [ ] Send a message through two repeaters.
- [ ] Receive an ACK at the bridge.
- [ ] Confirm a failed radio transmission does not mark a message
      as successfully forwarded.
- [ ] Confirm a successful transmission marks the message
      as forwarded.
- [ ] Confirm duplicate packets do not execute commands twice.

## 7. Relay tests

These tests require the relay controller to be implemented.

- [ ] Activate a relay using a valid command.
- [ ] Confirm the relay output is active HIGH.
- [ ] Confirm the relay returns to inactive LOW.
- [ ] Reject a relay command on a node without relay hardware.
- [ ] Reject a relay pulse longer than the configured maximum.
- [ ] Confirm duplicate commands do not activate the relay twice.

## 8. Battery and mailbox tests

These tests require the mailbox firmware to be implemented.

- [ ] Wake the mailbox from sleep.
- [ ] Send a message.
- [ ] Wait for an acknowledgement.
- [ ] Return to sleep after successful delivery.
- [ ] Handle an acknowledgement timeout.
- [ ] Confirm battery voltage is reported correctly.
- [ ] Confirm the mailbox does not act as an always-on repeater.

## 9. Final acceptance criteria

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
- [ ] Bridge MQTT integration works.
- [ ] Domoticz integration works.
- [ ] All three PlatformIO firmware environments build successfully.

## 10. Test records

Record each test with:

- Test date
- Firmware version
- Hardware used
- Test name
- PASS or FAIL
- Observed behaviour
- Notes or corrective action
