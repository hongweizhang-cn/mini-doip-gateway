# Phase 1.3 - Vehicle Identification Assessment

> Historical pre-implementation assessment. Its proposed behavior and source
> observations predate Phase 1.3-A through 1.3-D. For the verified current
> implementation and ISO 13400-2:2019 cross-check, use
> [PHASE1_3_E_CROSS_PHASE_INTEGRATION_REVIEW.md](./PHASE1_3_E_CROSS_PHASE_INTEGRATION_REVIEW.md).

## 1. Executive Summary

Phase 1.3 is the next protocol increment for the Mini DoIP Gateway and Tester Simulator. The implementation goal is a scoped IPv4 vehicle-discovery workflow: one Gateway DoIP Entity can answer vehicle-identification requests on UDP port 13400, send vehicle announcements after IP configuration, and advertise a VIN or the corresponding invalidity value, an EID, a GID or invalidity value, a logical address, and synchronization/action information. A Tester can send discovery requests, collect responses and announcements, select a discovered Entity, and then use the existing TCP Routing Activation path.

The project already has several reusable foundations:

- fixed-width, explicit big-endian Generic Header encoding and decoding;
- exact-size message encoding and decoding;
- payload-type constants for all three vehicle-identification request types and the common vehicle announcement/identification response;
- a portable `doip_result_t` convention;
- a single-threaded, single-client Windows TCP Server;
- a Windows Tester with bounded TCP connection and I/O handling;
- an existing Gateway Core that separates message processing from Winsock transport;
- Routing Activation state and response encoders;
- C99 CMake and CTest infrastructure.

The largest standard/implementation gap is that the existing Generic Header decoder deliberately accepts only protocol version `0x02` and inverse version `0xFD`. ISO 13400-2:2019 Table 16 assigns `0xFF` as the default protocol-version value for vehicle-identification request messages and also requires the inverse pattern `0x00`; `REQ 7.DoIP-156` states that a DoIP Entity shall ignore this default value in vehicle-identification requests. The Vehicle Identification implementation must therefore make discovery-header handling different from normal TCP header validation or add a bounded context-sensitive validation path.

The project also has no VIN/EID/GID data model, no Vehicle Announcement/Identification Response codec, no UDP socket module, and no discovery state in the Tester. These are the main Phase 1.3 additions. The TCP Server, TCP timeout machinery, Routing Activation state, and Gateway process-message API should not be redesigned for this phase.

This report does not claim ISO conformance. It proposes a minimal, verifiable V1.0 subset based on the local standard and the project's educational scope.

## 2. ISO 13400-2 Requirements Analysis

### 2.1 Scope and message role

Clause 7.4 defines vehicle identification and announcement requests and responses. Its purpose is to obtain the vehicle and Entity identifiers needed for an external Tester to discover the IP address, VIN/GID, logical address, EID, and further state of a DoIP Entity before subsequent TCP communication.

The relevant response behavior is request-specific:

- A vehicle identification request with no parameters asks matching DoIP Entities to respond after a random A_DoIP_Announce_Wait delay.
- A vehicle identification request with EID asks only the Entity whose EID matches the EID in the payload to respond.
- A vehicle identification request with VIN asks only the Entity whose configured VIN matches the VIN in the payload to respond.
- A vehicle announcement is transmitted by a DoIP Entity after it has obtained a valid IP address and is also represented by the same Payload Type and Table 5 body as the vehicle-identification response.

The standard does not make VIN the only identification mechanism. `REQ 8.DoIP-123` requires a DoIP Entity to be uniquely identifiable by VIN, EID, or both at any time. `REQ 8.DoIP-142` additionally requires EID and GID support where VIN availability cannot be guaranteed. GID is used to group multiple DoIP Entities that belong to the same vehicle, especially before VIN/GID synchronization is complete.

### 2.2 Entity identification, vehicle identification, and group identification

The terms should remain separate in the implementation:

- **DoIP Entity Identification** is the identity of the endpoint represented by one DoIP Gateway or Node: EID and logical address.
- **Vehicle Identification** is the identity of the vehicle represented primarily by VIN.
- **Vehicle Group Identification** is the GID used to associate multiple DoIP Entities with one vehicle while VIN or GID synchronization is incomplete or a valid VIN is unavailable.

The Gateway, as a simulated DoIP Entity, should own or receive the EID, GID, VIN, and logical-address configuration for the vehicle it represents. The Tester should treat these values as discovered information and never derive the Gateway identity from Routing Activation state.

VIN/GID synchronization is a vehicle-internal process. ISO 13400-2:2019 Clause 7.3 allows it to require time and leaves the detailed synchronization mechanism to the vehicle manufacturer. The project should not implement a synchronization protocol merely for a single-Entity demo. It should expose the standard invalidity values and synchronization-status field in the response body so the modeled state is externally observable.

### 2.3 Unconfigured VIN behavior

Clause 7.3 and Table 1 define invalidity values for unset parameters:

- VIN: 17 bytes of `0x00` or `0xFF`;
- logical address: `0x0000` or `0xFFFF`;
- EID: six bytes of `0x00` or `0xFF`;
- GID: six bytes of `0x00` or `0xFF`.

Table 5 says that if the VIN is not configured, it should be indicated using the invalidity value from Table 1 and that GID should then be used to associate DoIP Nodes with a vehicle. Table 7 defines VIN/GID synchronization status `0x00` as synchronized and `0x10` as incomplete; reserved values are not usable for this project.

VIN requests are 17-byte ASCII fields according to Table 4 and refer to the ISO 3779 VIN format. The local PDF does not include the detailed ISO 3779 character-validity rules; the project should validate the 17-byte fixed length and printable ASCII representation for a V1.0 implementation, and any stronger character or check-digit validation should be explicitly identified as project policy unless ISO 3779 is consulted separately.

### 2.4 Multiple Entities and network load

Clause 6.3.2 describes the normal later-start sequence: a connected Entity announces itself after IP configuration, while a client that joins later sends a broadcast vehicle-identification request to trigger responses. A VIN/GID synchronization status of `0x10` causes the client to track the vehicle and retry discovery after its vehicle-discovery timer expires.

For a generic vehicle-identification request, `REQ 8.DoIP-051` calls for a delayed Table 5 response after A_DoIP_Announce_Wait. Table 12 defines A_DoIP_Announce_Wait as a random value from 0 to 500 ms. This random delay is explicitly intended to spread responses and reduce UDP packet bursts when many DoIP Entities respond to the same broadcast.

A matching VIN or EID request also only elicits a response from a matching Entity according to `REQ 8.DoIP-052` and `REQ 8.DoIP-053`.

### 2.5 UDP transport

Clause 11.2 defines UDP port 13400 as `UDP_DISCOVERY`, while `UDP_TEST_EQUIPMENT_REQUEST` is a dynamically assigned UDP source/listen port in the range 49152-65535. The local standard states:

- the server listens on UDP_DISCOVERY;
- the client uses UDP_DISCOVERY as the destination port for requests;
- the client may dynamically assign its UDP_TEST_EQUIPMENT_REQUEST source port;
- responses to a request go to the client request port;
- announcements go to UDP_DISCOVERY;
- one DoIP message is transmitted per UDP datagram;
- source multicast/broadcast IP addresses shall be ignored.

Table 17 establishes that payload types `0x0001`, `0x0002`, and `0x0003` are UDP_DISCOVERY requests, while payload type `0x0004` is permitted on UDP_DISCOVERY and UDP_TEST_EQUIPMENT_REQUEST.

Table 20 distinguishes request and response addressing:

- identification request: client to UDP_DISCOVERY;
- identification response: unicast to the dynamic Tester port;
- vehicle announcement: UDP multicast/UDP_DISCOVERY behavior for the listening side, with the IPv4 announcement target explicitly defined by `REQ 8.DoIP-125`.

IPv6 is outside the current project scope. `REQ 8.DoIP-155` defines IPv6 announcements to FF02::1, but the project is currently IPv4/Windows-oriented and has no IPv6 socket or address-management code. An IPv6 implementation should not be added until IPv4 discovery is complete and validated.

### 2.6 Generic Header and invalid UDP datagrams

Clause 9.2 requires a Generic Header on all DoIP messages, including UDP datagrams. Table 16 uses 8 bytes with protocol version, inverse protocol version, 2-byte payload type, and 4-byte payload length.

For vehicle-identification requests, `REQ 7.DoIP-156` states that protocol version `0xFF` is the default and shall be ignored. This is a special discovery-only requirement. Other normal DoIP messages in this project continue to use `0x02`/`0xFD`.

Clause 9.3/REQ 7.DoIP-122 requires one DoIP message per UDP datagram. Therefore, receive code must reject trailing bytes instead of attempting TCP-style stream framing.

The project does not need to implement a UDP Generic Header NACK message in this phase unless it is intentionally selected as a scoped test feature. Table 19 defines NACK behavior, but the user request asks for assessment, not implementation. For UDP discovery V1.0, the practical behavior is to ignore unsupported or malformed datagrams and apply one UDP datagram = one complete DoIP message validation rule. TCP invalid-header NACK behavior remains outside the scope of this phase.

## 3. Vehicle Identification Message Analysis

| Message | Payload Type | Payload Length | Payload structure |
|---|---:|---:|---|
| Vehicle Identification Request | `0x0001` | 0 | No payload parameters |
| Vehicle Identification Request with EID | `0x0002` | 6 | EID, 6 bytes |
| Vehicle Identification Request with VIN | `0x0003` | 17 | VIN, 17 ASCII bytes |
| Vehicle Announcement / Vehicle Identification Response | `0x0004` | 33 | VIN[17], logical address[2], EID[6], GID[6], further action required[1], VIN/GID sync status[1] |

The Table 5 fields are:

1. VIN at offset 0, length 17.
2. Logical Address at offset 17, length 2.
3. EID at offset 19, length 6.
4. GID at offset 25, length 6.
5. Further Action Required at offset 31, length 1.
6. VIN/GID Synchronization Status at offset 32, length 1.

Table 5 is mandatory for both announcements and identification responses. The VIN/GID synchronization status is optional in Table 5 support but represented in the fixed response body because it is a Table 5 field. In V1.0, a project policy of `0x00` synchronized can be used for a valid and internally consistent identity; `0x10` incomplete can be surfaced for explicit unconfigured/synchronization cases. The project should not interpret reserved or VM-specific further-action values.

Table 6:

- `0x00`: no further action required.
- `0x10`: routing activation required to initiate central security.
- `0x11`-`0xFF`: VM-specific or reserved; this project cannot infer semantics beyond Table 6.

Table 7:

- `0x00`: VIN and/or GID synchronized.
- `0x10`: incomplete; VIN and GID are not synchronized.

The response to a generic request is delayed. For matching EID/VIN requests, only a matching Entity responds. The existing one-Gateway model means one response, while future multi-Entity support would need independent delayed timers or a shared discovery handler that selects all matching Entities.

## 4. VIN / EID / GID Data Model

A small V1.0 structure should be explicit and independent of Routing Activation:

```c
typedef struct {
    uint8_t vin[17];
    uint8_t eid[6];
    uint8_t gid[6];
    uint16_t doip_entity_logical_address;
    uint8_t further_action_required;
    uint8_t vin_gid_sync_status;
} doip_vehicle_identity_t;
```

This is a design recommendation only; no implementation is being made in this assessment. It is preferable to add this structure alongside Vehicle Identification codec modules rather than directly to `doip_gateway_t` until the call chain and ownership are finalized.

### VIN management

VIN management belongs to Gateway configuration. The 17 bytes should be copied into fixed storage, not represented as a mutable C string because the invalidity value can contain `0x00`. VIN request matching should compare all 17 bytes exactly. A useful API would distinguish configured/unconfigured state and expose either the ASCII VIN or a standardized invalidity pattern.

### EID management

EID is a 6-byte DoIP Entity identifier. If the implementation uses a network-interface MAC address, that address should be copied into the 6-byte EID field. The project should not assume a MAC address exists: an explicitly configured EID is more portable. EID matching is exact and is independent of VIN matching.

### GID management

GID is a 6-byte vehicle-group identifier used when a valid VIN cannot be guaranteed. In the current one-vehicle/single-Entity model, a project-configured GID is sufficient. Future VIN/GID synchronization should remain outside this V1.0 implementation because Clause 7.3 leaves synchronization details to the VM.

### Logical address ownership

The existing `doip_gateway_t.doip_entity_logical_address` already owns the Gateway Entity logical address. Vehicle Identification should reuse this field, and it should remain separate from Tester Source Addresses and future ECU logical addresses. This separation also prevents Phase 1.4 from accidentally overwriting the DoIP Entity logical address.

No multi-Entity or multi-vehicle configuration framework is needed for V1.0. The cleanest boundary is: one `doip_gateway_t` instance owns one identity and one routing state, while a future vehicle/entity registry can be added around it.

## 5. UDP Discovery Architecture

The recommended architecture is a small UDP transport module used independently of the TCP Server:

```text
Tester/Client
  UDP request socket
    -> Generic Header / Vehicle Identification codec
    -> send to 255.255.255.255:13400
    -> receive on UDP_TEST_EQUIPMENT_REQUEST port
    -> Vehicle Identity store
    -> select IP address and logical address
    -> existing TCP Tester/Server -> Routing Activation

Gateway/Server
  UDP listener on IPv4 13400
    -> receive datagram
    -> validate source IP and one-message datagram size
    -> Generic Header / Vehicle Identification codec
    -> Gateway Vehicle Identity matching
    -> unicast/announce response to the selected port/address
```

The UDP module should own Winsock startup/shutdown only for its socket lifetime. It should not merge with `doip_tcp_server_t`, because the TCP object already owns listener/client lifecycle and cannot represent datagram source addresses or UDP response targets.

A synchronous UDP listen loop is sufficient for V1.0 if it runs independently from the TCP Server. This can be a second blocking receive function in the same executable, but the Windows implementation must not use two threads solely to make the demonstration work unless a stop path requires it. Because the project already uses a single synchronous TCP run loop and console stop control, the least disruptive design is:

- add separate `doip_udp_discovery_server_t` and `doip_udp_discovery_tester_t` APIs;
- let the Gateway executable start both UDP and TCP? That does require concurrent service loops, because TCP and UDP cannot share one blocking receive loop.
- alternatively, use `select()` in one transport run loop to monitor the TCP listen socket and UDP discovery socket. This reuses the existing single-threaded Windows style and avoids unnecessary worker threads.

The first option is easiest to implement but may require a thread or a separate process. The second is preferable for V1.0 only if the TCP Server run loop can be evolved carefully. The project should not introduce a broad async socket framework.

Vehicle announcements should be sent to IPv4 limited broadcast, with UDP destination port 13400. Responses to identification requests are unicast to the dynamic tester port learned from `recvfrom()`. Announcements must not be sent to the request source port or to the request source address as an identification response would.

The UDP listener should:

- accept only an IPv4 numeric bind address for V1.0;
- use SO_BROADCAST when sending announcements;
- set SO_REUSEADDR only if it is required for loopback/test sharing and is documented;
- ignore source broadcast/multicast addresses;
- enforce one datagram, one message;
- cap received datagram size at a small project maximum before payload validation;
- send one complete DoIP message per datagram;
- close sockets and call WSACleanup only through its lifecycle APIs.

## 6. Current Project Architecture Assessment

### 6.1 Protocol layer

Reusable:

- `doip_header_t`, `doip_header_encode()`, and `doip_header_decode()` provide explicit big-endian field handling.
- `doip_message_encode()` and `doip_message_decode()` enforce exact message size.
- `doip_payload_copy()` and `doip_payload_check_length()` provide capacity primitives.
- `doip_payload_type.h` already declares all vehicle-identification payload types.
- `doip_types.h` defines one shared result convention.

Gaps:

- no Vehicle Identification Request codec for 0/6/17-byte payload bodies;
- no Vehicle Announcement/Identification Response codec for the 33-byte Table 5 body;
- no VIN/EID/GID validation or fixed invalidity representation;
- no context-sensitive discovery protocol-version policy;
- no unsupported payload dispatcher for Gateway discovery;
- no UDP-specific datagram exact-length handling beyond existing complete-buffer message validation.

The existing Header API should be retained, but its strict version validation should not be blindly called for all discovery requests. A discovery-specific decode policy can accept `0xFF/0x00` only for payload type `0x0001/0x0002/0x0003`, while normal encoders use the ISO 13400-2:2019 version `0x03/0xFC`.

### 6.2 Gateway architecture

`doip_gateway_t` currently contains Routing Activation state, the DoIP Entity logical address, and a list of configured Tester addresses. This is compact and appropriate.

Vehicle identity should be a separate configuration block rather than mixed into Routing Activation state:

- Routing Activation state answers address activation questions.
- Vehicle identity answers VIN/EID/GID and discovery questions.
- Logical address is shared identity and should remain in Gateway configuration.

The current `doip_gateway_process_message()` should retain its Routing Activation responsibility and dispatch only that supported payload type. Phase 1.3 should add a separate discovery handler API or extend dispatch with an explicit identity-processing API. The gateway core should not become a Winsock-aware class.

The existing entity logical-address field can be reused. It already checks for a nonzero value and should serve as the Table 5 logical-address field. VIN/EID/GID configuration can be initialized in a new identity API.

### 6.3 Tester architecture

`doip_tester_run()` is a focused TCP operation: WSAStartup, connect, send Routing Activation Request, receive/decode the response, validate addresses and success code, and cleanup. It has no discovery state or UDP socket.

The Tester needs separate discovery APIs and a discovered-Entity data structure. TCP connection and Routing Activation should remain separate operations so the discovered IP address can be selected first.

### 6.4 Transport architecture

TCP and UDP should share protocol codecs and message data types, but not socket state. The TCP Server and UDP Listener should have separate starts/stops and separate buffer bounds.

TCP reads bytes and frames complete messages using a Generic Header plus a declared payload length. UDP receives one datagram and must validate that the datagram length equals 8 plus the Generic Header payload-length field. It must not concatenate or split datagrams.

The existing TCP payload safety limit is project-local. UDP discovery payloads are tiny in V1.0, so a separate 64-byte or similarly bounded discovery datagram limit is reasonable. The exact limit should be a named local constant and may be 1024 or 4096 bytes for a conservative implementation, but should not be claimed as an ISO maximum.

### 6.5 Known test and API risks

- The current main executable defaults to loopback `127.0.0.1`, which is suitable for TCP tests but not broadcast discovery.
- The Gateway TCP Server and Tester call WSAStartup independently.
- The UDP implementation must avoid adding another cleanup owner that can WSACleanup twice while TCP remains active.
- The existing strict protocol-version validation can reject valid discovery request values unless the discovery path is isolated.
- There is no source-IP validation in any protocol codec, so datagram source-address filtering must occur in the UDP transport.

## 7. Gateway Implementation Assessment

Minimum Gateway changes:

1. Add fixed storage for VIN, EID, GID, and further-action/sync status.
2. Add codec encode/decode functions for payload types `0x0001`, `0x0002`, `0x0003`, and `0x0004`.
3. Add a discovery request handler that validates exact payload length and performs EID or VIN matching.
4. Use the existing Entity logical address in the Table 5 logical-address field.
5. Add an UDP listener on port 13400 for IPv4.
6. Implement generic request delayed random response in the range 0-500 ms.
7. Implement the three initial announcements after a valid IP configuration: 3 transmissions, 500 ms interval.
8. Send requests responses unicast to the Tester source address/UDP_TEST_EQUIPMENT_REQUEST port.
9. Send announcements to the limited broadcast address on UDP_DISCOVERY.
10. Ignore multicast/broadcast source IP addresses and malformed or unsupported datagrams.

The Gateway does not need to implement the VIN/GID synchronization procedure. It can report synchronized or incomplete status based on configuration. It does not need to implement a detailed vehicle-discovery retry timer for V1.0 unless the project wants to simulate incomplete VIN/GID status.

No routing activation redesign is needed. Discovery should only use the existing logical address and leave activation state untouched.

## 8. Tester Simulator Implementation Assessment

Minimum Tester changes:

1. Add a UDP socket that binds dynamically and is ready before transmitting.
2. Send a generic `0x0001` broadcast request to port 13400.
3. Optionally send EID `0x0002` or VIN `0x0003` requests.
4. Receive vehicle announcements on UDP_DISCOVERY and identification responses on the dynamic Tester port.
5. Decode and store 33-byte Table 5 bodies.
6. Deduplicate records by EID or IP/EID pair when repeated announcements or duplicate replies arrive.
7. Add selection by VIN or EID and expose the selected IP address, port, logical address, VIN, EID, and GID.
8. Use the selected IP address and existing TCP Tester API for Routing Activation.

The existing TCP Tester currently accepts the IP address and logical addresses as arguments and performs activation immediately. A discovery-then-TCP API should first discover and select, then pass the discovered IP and Entity address to the existing function. This preserves the current code rather than merging UDP and TCP into one overly broad API.

The Tester is also responsible for `A_DoIP_Ctrl` collection. Table 12 gives a 2-second maximum response collection period for a UDP broadcast. For V1.0, the discovery call can return after 2 seconds or after a selection rule, but it must keep collecting/handling datagrams during that window and must not assume the first response is the final answer.

## 9. Timing and Resource Management

| Parameter | ISO value from Table 12 | V1.0 interpretation |
|---|---|---|
| A_DoIP_Ctrl | 2 s | Maximum UDP broadcast response collection period for the Tester |
| A_DoIP_Announce_Wait | random 0-500 ms | Generic request response delay and initial announcement delay |
| A_DoIP_Announce_Interval | 500 ms | Interval between the three initial announcements |
| A_DoIP_Announce_Num | 3 | Number of announcements after valid IP configuration |

These are standard values where Table 12 is the source. Project implementation details can use `SO_RCVTIMEO`, `select()`, or a monotonic deadline, but that is not a new ISO requirement.

Phase 1.3 does not require implementing TCP alive check, response NACK behavior, or diagnostic message deadlines. Those mechanisms are for later phases or unrelated TCP behavior. Existing TCP timeout deadlines remain applicable and should not be altered.

Resource controls:

- fixed receive/send buffers;
- exact datagram and payload sizes;
- lifecycle stop flag for UDP listeners;
- no dynamic allocation during receive hot paths;
- no detached or unbounded threads;
- separate cleanup for UDP and TCP sockets;
- stop and shutdown behavior tested independently.

## 10. Test Strategy

### 10.1 Codec unit tests

Add focused portable tests for:

- vehicle-identification request with no payload encodes/decodes to length 0;
- EID request encodes exact 6-byte big-endian payload unchanged;
- VIN request encodes exact 17-byte payload and rejects invalid length;
- Table 5 response encodes/decodes 33 bytes exactly;
- all 16-bit and 8-bit fields are encoded in the correct positions;
- invalid VIN patterns are classified only according to Table 1 project rules;
- invalid EID/GID patterns are rejected or classified, depending on whether validation or invalidity representation is being tested;
- wrong payload length for every message returns `DOIP_RESULT_INVALID_LENGTH`;
- too-small output buffers return `DOIP_RESULT_BUFFER_TOO_SMALL`;
- invalid header protocol/inverse patterns are rejected outside the discovery default context;
- discovery-specific `0xFF/0x00` handling is accepted for `0x0001/0x0002/0x0003`;
- unsupported payload type is not dispatched as an identification message;
- trailing bytes and exact size mismatch are rejected.

### 10.2 Gateway UDP integration tests

On Windows loopback:

- receive and respond to a generic `0x0001` broadcast request;
- verify no response for a mismatched EID request;
- verify a response for a matching EID;
- verify no response for a mismatched VIN;
- verify a response for a matching VIN;
- verify a 33-byte Table 5 response with configured VIN/EID/GID/logical address;
- verify invalid VIN/GID values and `0x10` sync status when deliberately configured;
- verify three announcements with 500 ms intervals if timing test hooks allow;
- verify announcement destination is limited broadcast and UDP destination port is 13400;
- verify identification response goes to the UDP_TEST_EQUIPMENT_REQUEST port;
- send an undersized/oversized datagram and verify it is ignored or rejected by transport policy;
- send source multicast/broadcast filtering cases where supported;
- verify shutdown closes the UDP socket and does not affect existing TCP resources.

Broadcast loopback may be restricted by Windows firewall or virtual adapters. A loopback test can bind to `127.0.0.1` and send a request to a loopback broadcast address, but a real limited-broadcast test should also be categorized as environment-dependent. It should not be expected to work through every VPN or virtual NIC.

### 10.3 Tester integration tests

- send a generic discovery request on a dynamically assigned UDP source port;
- collect one Table 5 response;
- collect repeated announcements;
- decode VIN, EID, GID, logical address, and status fields;
- select by VIN;
- select by EID;
- test deduplication;
- test a 2-second response collection timeout;
- test discovery then TCP connection;
- run Routing Activation after discovery and verify the existing success path remains unchanged;
- test malformed/unsupported UDP datagrams;
- test discovery socket cleanup.

The real UDP loopback test must use two Winsock UDP sockets or two processes. Unit tests that only invoke codec/matching functions are not sufficient for discovery behavior.

## 11. Identified Gaps and Risks

### Standard conflicts

1. **Protocol-version conflict**
   - Current code requires `0x02/0xFD` for every header.
   - Table 16/REQ 7.DoIP-156 allows `0xFF/0x00` for vehicle-identification requests.
   - Impact: the Gateway cannot decode a standards-based discovery request without a context-specific exception.

2. **No UDP architecture**
   - The current TCP Server and Tester do not open UDP sockets.
   - Impact: there is no announcement or discovery exchange.

3. **No identity model**
   - VIN, EID, GID, and further-action/sync status are absent.
   - Impact: Table 5 and request matching cannot be implemented.

### Engineering risks

- **Multithreading risk:** starting UDP and TCP without a clear shared lifecycle could introduce two independent stop and WSACleanup owners.
- **Socket binding risk:** UDP 13400 must be bound correctly; Windows firewall and virtual adapters can block broadcast tests.
- **Datagram risk:** UDP datagram size must not be interpreted as a TCP stream.
- **Timing risk:** random delay tests are naturally nondeterministic. Tests should use a bounded range, an injected/deterministic timer, or an upper/lower assertion rather than exact wall-clock samples.
- **Identity risk:** invalidity values contain all-zero or all-`0xFF` bytes, so VIN/EID/GID must not assume null-terminated strings.
- **V1.0 scope risk:** VIN/GID synchronization can become an overly complex vehicle-internal protocol if implemented speculatively. It should only be reported initially.
- **IPv6 risk:** defer because it would require additional address parsing, multicast joining, and Windows socket configuration.

### Existing code observations

- The existing Header, Message, and Payload modules perform no project-specific protocol behavior, which is suitable for reuse.
- The existing Gateway response size is fixed for Routing Activation and should remain fixed.
- The existing Tester TCP response limit of 4096 bytes is project-local and is not a discovery payload limit.
- The existing TCP Server binds to a numeric IPv4 address and is single-client, which is appropriate for V1.0.
- The existing Routing Activation source-address list is exact, while the future ECU routing table should remain separate.
- The project has already declared Vehicle Identification payload constants, which reduces future header-type additions.

## 12. Proposed Implementation Work Packages

### 1.3-A: Vehicle Identity Data Model and Configuration

**Objective:** Define the identity fields and management API without changing transport behavior.

**Required changes:**

- add fixed-size VIN/EID/GID structures;
- add invalidity constants and helper functions;
- add identity initialization to Gateway or a dedicated identity object;
- reuse the existing DoIP Entity logical-address field;
- keep identity independent of Routing Activation state.

**Dependencies:** None, except established naming and `doip_result_t` conventions.

**Expected tests:**

- valid identity initialization;
- VIN/EID/GID invalidity values;
- fixed-size storage;
- exact EID/VIN match helpers.

**Acceptance criteria:**

- identity state is initialized without affecting Routing Activation;
- no C string assumption is made for VIN, EID, or GID;
- entity logical address remains separate from Tester Source Addresses.

### 1.3-B: Vehicle Identification Message Codec

**Objective:** Encode/decode all Phase 1.3 payload bodies and their exact lengths.

**Required changes:**

- add three request codecs;
- add Table 5 common response/announcement codec;
- add discovery-specific protocol-version handling;
- add payload-type dispatch or documented unsupported behavior.

**Dependencies:** 1.3-A for identity field types.

**Expected tests:**

- codec unit tests listed above;
- big-endian logical-address tests;
- incorrect payload lengths;
- invalid Generic Header and unsupported payload types.

**Acceptance criteria:**

- exact Table 2/3/4/5 lengths;
- no buffer overlap or capacity errors;
- VIN/EID/GID fields remain fixed-width;
- ordinary ISO 13400-2:2019 `0x03/0xFC` handling remains unchanged.

### 1.3-C: Gateway UDP Discovery and Announcements

**Objective:** Implement one IPv4 discovery listener and initial announcements.

**Required changes:**

- add a UDP Server/Listener state and lifecycle API;
- bind UDP 13400;
- receive and validate one-message datagrams;
- handle generic/EID/VIN matching;
- send unicast identification responses;
- send three limited-broadcast announcements with 500 ms interval after a valid IP configuration;
- add a 0-500 ms random delayed generic response.

**Dependencies:** 1.3-A and 1.3-B.

**Expected tests:**

- real UDP loopback integration tests;
- broadcast behavior and environment limits;
- UDP socket shutdown;
- matching/nonmatching requests;
- announcement counts and intervals.

**Acceptance criteria:**

- a generic request produces one matching response;
- EID/VIN mismatches produce no response;
- announcements use port 13400 and limited broadcast;
- identification responses use the Tester request port;
- no TCP routing state is mutated by discovery.

### 1.3-D: Tester UDP Discovery and TCP Selection

**Objective:** Let the Tester discover and select an Entity before Routing Activation.

**Required changes:**

- add dynamic UDP source socket;
- send generic/EID/VIN requests;
- collect for A_DoIP_Ctrl (2 s);
- decode/store Table 5 records;
- add VIN/EID selection;
- pass selected IP/entity address to the existing TCP Tester.

**Dependencies:** 1.3-B and preferably 1.3-C.

**Expected tests:**

- request transmission;
- announcement/response receipt;
- VIN/EID filtering;
- discovery timeout;
- discovery-then-Routing Activation integration.

**Acceptance criteria:**

- at least one discovered Entity can be selected;
- repeated response/announcement data is handled safely;
- selected IP and Entity address feed an existing successful TCP activation;
- UDP resources are cleaned after discovery.

### 1.3-E: Integration Tests and Documentation

**Objective:** Verify the full V1.0 discovery workflow and document limits.

**Required changes:**

- add CMake test targets;
- add portable and Windows integration tests;
- update only documentation allowed in implementation phases later, not this assessment;
- produce verification evidence and known limitation notes.

**Dependencies:** 1.3-A through 1.3-D.

**Expected tests:**

- full CTest;
- UDP loopback integration;
- discovery plus TCP Routing Activation;
- socket cleanup and restart;
- broadcast behavior in the available Windows environment.

**Acceptance criteria:**

- build and relevant CTest suite pass;
- no regression in existing TCP/Timeout/Activation tests;
- results distinguish real UDP loopback evidence from unit-only matching;
- no claim of full ISO, IPv6, or VIN/GID synchronization conformance.

## 13. V1.0 Minimum Scope

### Minimum implementation

- Generic, EID, and VIN identification request codecs.
- Table 5 common response/announcement codec.
- VIN, EID, GID, logical address, further-action code, and sync status identity fields.
- One IPv4 Gateway identity and UDP discovery listener.
- Generic request random delay between 0 and 500 ms.
- Three announcements at 500 ms interval after valid IP configuration.
- Identification response unicast to the dynamic Tester port.
- Announcement limited-broadcast destination and UDP_DISCOVERY port.
- Tester discovery, record collection, and VIN/EID selection.
- Discovery followed by existing TCP Routing Activation.
- Loopback and Windows UDP integration tests.

### Defer until later

- IPv6 and FF02::1 multicast announcements.
- VIN/GID master synchronization protocol.
- Multiple concurrent UDP Gateway entities or multiple vehicles.
- Vehicle-discovery retry timer for incomplete sync status beyond reporting the status.
- Generic Header UDP NACK transmission.
- VM-specific further-action semantics.
- Alive Check.
- Diagnostic Message routing.
- ECU configuration and multi-ECU routing.
- TLS.

## 14. Acceptance Criteria

Phase 1.3 implementation should be accepted only when:

1. The exact Table 2/3/4/5 payload lengths and field offsets are covered by unit tests.
2. The discovery version exception accepts only the standard discovery default context and does not weaken normal TCP header validation.
3. Generic requests receive a delayed response in the 0-500 ms project-policy implementation range.
4. EID and VIN mismatches do not produce a response.
5. Announcements are sent three times at a 500 ms interval and use limited IPv4 broadcast plus UDP_DISCOVERY.
6. Identification responses are unicast to the UDP_TEST_EQUIPMENT_REQUEST port derived from the request datagram.
7. The Tester can collect, deduplicate, and select an Entity by VIN or EID.
8. Discovery-selected IP/address data can be passed to existing TCP Routing Activation without changing activation state.
9. UDP/TCP shutdown cleanup is verified and leaves no socket or Winsock leak.
10. Existing TCP timeout and Routing Activation tests show no regression.
11. Documentation explicitly excludes full ISO conformance and unimplemented VIN/GID synchronization.

## 15. ISO Requirement Traceability Matrix

| Requirement / Clause | Description | Support Level | Project Impact |
|---|---|---|---|
| Table 16 / Clause 9.2 / REQ 7.DoIP-036, 037 | Generic Header in all DoIP messages | Mandatory | Reuse Header/Message codec; add discovery-specific `0xFF/0x00` policy |
| REQ 7.DoIP-156 / Table 16 | Ignore default vehicle-identification protocol version `0xFF` | Mandatory for identification requests | Default-version exception is confined to the three Vehicle Identification Request payload types; ordinary 2019 headers use `0x03/0xFC` |
| Table 17 / Clause 9.4 Table 20 / Table 41 | Table 17 lists Payload Types; Tables 20 and 41 define relevant port roles | Mandatory for listed types | Add UDP handling for `0x0001`-`0x0004`; use the correct separate port references |
| REQ 7.DoIP-122 / Clause 9.3 | One DoIP message per UDP datagram | Mandatory | Datagram receive must reject trailing or coalesced data |
| REQ 7.DoIP-031 / Clause 9.3 | Ignore broadcast/multicast source IP packets | Mandatory | Add source address validation in UDP receive path |
| REQ 8.DoIP-046 / Table 2 | Generic vehicle identification request | Mandatory | Add 0-byte payload codec and generic Gateway handler |
| REQ 8.DoIP-047 / Table 3 | Vehicle identification request with EID | Optional for EID-request feature; mandatory/conditional by Table 17 support condition | V1.0 should implement it because VIN/EID/GID support is core to this project subset |
| REQ 8.DoIP-048 / Table 4 | Vehicle identification request with VIN | Mandatory | Add 17-byte VIN codec and exact match |
| REQ 8.DoIP-049 / Table 5 | Vehicle announcement/identification response | Mandatory | Add 33-byte codec and Gateway/Tester decoding |
| REQ 8.DoIP-050 | Send announcement `A_DoIP_Announce_Num` times at interval | Mandatory | Implement 3 announcements at 500 ms; only after valid IP |
| REQ 8.DoIP-051 / Table 12 | Delayed response to generic vehicle identification request | Mandatory | Random 0-500 ms delay |
| REQ 8.DoIP-052 | VIN matching response behavior | Mandatory | Exact VIN match only |
| REQ 8.DoIP-053 | EID matching response behavior | Conditional/optional feature support; required if EID request support is implemented | Exact EID match and no response on mismatch |
| REQ 8.DoIP-123 | Unique VIN and/or EID identification | Mandatory | Gateway identity must provide EID at all times and VIN or invalidity |
| REQ 8.DoIP-142 | EID and GID if VIN cannot always identify | Conditional | Use invalidity and GID fields when VIN unavailable |
| REQ 8.DoIP-143 / Clause 7.3 | GID synchronization support | Conditional | V1.0 reports status; detailed synchronization is deferred |
| REQ 8.DoIP-125 | IPv4 limited broadcast for vehicle announcement | Mandatory on IPv4 | Gateway announcement UDP target and port 13400 |
| REQ 8.DoIP-155 | IPv6 link-local multicast for announcement | Conditional, Not Applicable to current IPv4 scope | Defer IPv6 implementation |
| Table 12 A_DoIP_Ctrl | 2 s UDP response wait/collection | Mandatory for Tester behavior | Add a 2 s discovery collection deadline |
| Table 12 A_DoIP_Announce_Wait | Random 0-500 ms | Mandatory | Gateway request/initial-announcement timing |
| Table 12 A_DoIP_Announce_Interval | 500 ms | Mandatory | Announcement send interval |
| Table 12 A_DoIP_Announce_Num | 3 times | Mandatory | Announcement repetition count |
| Table 41 / REQ 4.DoIP-008 | Server listens on UDP_DISCOVERY | Mandatory | Gateway bind 13400 |
| Table 41 / REQ 4.DoIP-009 | Server sends unsolicited UDP on UDP_DISCOVERY | Mandatory | Announcements destination 13400 |
| REQ 4.DoIP-010 | Client listens on UDP_DISCOVERY for unsolicited messages | Mandatory | Tester bind/listen for announcements |
| REQ 4.DoIP-011 | Client sends UDP requests to UDP_DISCOVERY | Mandatory | Tester sends requests destination 13400 |
| REQ 4.DoIP-135 / 136 | Dynamic request source port and 2 s listen | Mandatory | Bind dynamic UDP_TEST_EQUIPMENT_REQUEST source port |
| REQ 4.DoIP-137 | Server response to request source/dynamic port | Mandatory | Use `recvfrom()` peer address and port |
| Table 1 | Invalid VIN/EID/GID/logical address values | Conditional | Represent invalid values in the identity model |
| Table 6 | Further action required codes | Mandatory Table 5 field | V1.0 may use `0x00`; central security `0x10` semantics remain out of scope |
| Table 7 | VIN/GID synchronization status | Optional field support / project scope | V1.0 can expose `0x00` and `0x10` values |
| Clause 6.3.1 | Multiple Entities associated through VIN/GID | Conditional | Single-Entity model; GID field retained, synchronization deferred |
| Clause 6.3.2 | Multiple vehicles in one network | Conditional | Tester can store multiple records; multi-Gateway concurrency deferred |
| REQ 8.DoIP-144 / Table 6 0x10 | Routing activation for central security | Conditional | Must not implement unless central-security activation is added |
| Table 20 | UDP request/response/announcement addressing | Mandatory mapping | Implement request unicast/broadcast and response unicast policies |
| Clause 11.2 | UDP implementation and port rules | Mandatory | Independent Winsock UDP module |

## 16. Conclusion

Phase 1.3 is feasible without redesigning the completed TCP, Routing Activation, or timeout modules. The implementation should add a fixed vehicle identity, payload-specific codecs, an independent UDP discovery transport, Gateway response/announcement logic, and a Tester discovery/selection layer.

The primary version-handling rule is that Vehicle Identification Requests may use `0xFF/0x00` in their defined context, while ordinary ISO 13400-2:2019 messages use `0x03/0xFC`. The Phase 1.3-E review records and corrects the earlier implementation's `0x02/0xFD` version mismatch.

The recommended implementation sequence is identity model, codecs, Gateway UDP behavior, Tester discovery and selection, then integration tests and documentation. IPv6, full VIN/GID synchronization, UDP NACK, multi-Entity concurrency, and central-security activation should be deferred.

The expected V1.0 result is a one-Vehicle, one-DoIP-Entity demonstration: a Tester discovers the Entity over UDP, collects VIN/EID/GID/logical-address information, selects it, and then establishes the existing TCP Routing Activation flow.
